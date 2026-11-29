// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_auth_local.hpp"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

namespace bf::net {
namespace {
void wipe(char* bytes, size_t count) noexcept {
    volatile char* output=bytes;
    while(count--) *output++=0;
}
struct File {
    int descriptor{-1};
    explicit File(int value):descriptor(value){}
    ~File(){if(descriptor>=0)close(descriptor);}
};
bool inside(const std::filesystem::path& root,const std::filesystem::path& file) {
    auto a=root.begin(),b=file.begin();
    for(;a!=root.end();++a,++b)if(b==file.end()||*a!=*b)return false;
    return b!=file.end();
}
bool unchanged(const struct stat& a,const struct stat& b) {
    return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_size==b.st_size&&
           a.st_mtimespec.tv_sec==b.st_mtimespec.tv_sec&&a.st_mtimespec.tv_nsec==b.st_mtimespec.tv_nsec&&
           a.st_ctimespec.tv_sec==b.st_ctimespec.tv_sec&&a.st_ctimespec.tv_nsec==b.st_ctimespec.tv_nsec;
}
OriginalMacAuthClockSample currentClock() {
    timeval now{};
    struct timezone zone{};
    const bool succeeded=gettimeofday(&now,&zone)==0;
    return {uint32_t(now.tv_sec),zone.tz_minuteswest,zone.tz_dsttime,succeeded};
}
}
SessionAuthCredentials::~SessionAuthCredentials(){clear();}
SessionAuthCredentials::SessionAuthCredentials(SessionAuthCredentials&& other) noexcept
    :bytes_(other.bytes_),lengths_(other.lengths_){other.clear();}
SessionAuthCredentials& SessionAuthCredentials::operator=(SessionAuthCredentials&& other) noexcept {
    if(this!=&other){clear();bytes_=other.bytes_;lengths_=other.lengths_;other.clear();}
    return *this;
}
bool SessionAuthCredentials::set(AuthCredentialKind kind,std::string_view value) noexcept {
    const auto index=static_cast<size_t>(kind);
    if(index>=bytes_.size())return false;
    // A caller may pass a view into this buffer. Copy before clearing it.
    std::array<char,40> temporary{};
    const bool valid=value.size()<temporary.size()&&value.find('\0')==std::string_view::npos;
    if(valid)std::copy(value.begin(),value.end(),temporary.begin());
    wipe(bytes_[index].data(),bytes_[index].size());lengths_[index]=0;
    if(valid){bytes_[index]=temporary;lengths_[index]=value.size();}
    wipe(temporary.data(),temporary.size());
    return valid;
}
std::string_view SessionAuthCredentials::get(AuthCredentialKind kind)const noexcept {
    const auto index=static_cast<size_t>(kind);
    return index<bytes_.size()?std::string_view(bytes_[index].data(),lengths_[index]):std::string_view{};
}
void SessionAuthCredentials::clear() noexcept {
    for(auto& bytes:bytes_)wipe(bytes.data(),bytes.size());
    lengths_.fill(0);
}
LocalAuthResult prepareLocalAuthentication(const AuthInputRequest& request,const LocalAuthOptions& options) {
    LocalAuthResult result;
    const auto plan=planAuthenticationInputs(request);
    result.assembly.identity=plan.identity;
    auto fail=[&](AuthInputIssue issue,std::string diagnostic) {
        result.assembly.issue=issue;result.assembly.diagnostic=std::move(diagnostic);
        result.assembly.responses.clear();result.archives.clear();return result;
    };
    auto cancelled=[&](){return options.cancelled&&options.cancelled();};
    auto cancel=[&](){result.cancelled=true;return fail(AuthInputIssue::None,"Authentication preparation cancelled");};
    if(!plan.supported())return fail(plan.issue,plan.diagnostic);
    if(cancelled())return cancel();
    SuppliedAuthenticationInputs supplied;
    supplied.punkBusterEnabled=options.punkBusterEnabled;
    for(const auto& response:plan.responses) {
        const auto key=options.credentials?options.credentials->get(response.credential):std::string_view{};
        if(key.empty()) {
            const bool base=response.credential==AuthCredentialKind::Battlefield1942;
            return fail(base?AuthInputIssue::MissingBaseKey:AuthInputIssue::MissingExpansionKey,
                        "Enter your owned "+std::string(authProductName(response.credential))+" key to join this server");
        }
        supplied.keys[response.credential]=key;
    }
    if(options.dataDirectory.empty()||!options.resolveArchive)
        return fail(AuthInputIssue::MissingArchiveChecksum,"Installed Data directory and archive resolver are required for authentication");
    try {
        std::error_code error;
        const auto root=std::filesystem::canonical(options.dataDirectory,error);
        if(error||!std::filesystem::is_directory(root))
            return fail(AuthInputIssue::MissingArchiveChecksum,"Installed Data directory is unavailable for authentication");
        for(const auto& response:plan.responses) {
            if(cancelled())return cancel();
            if(supplied.archiveChecksums.count(response.archivePath))continue;
            const auto resolved=options.resolveArchive(response.archivePath);
            if(cancelled())return cancel();
            error.clear();
            const auto path=std::filesystem::canonical(resolved,error);
            if(resolved.empty()||error||!inside(root,path))
                return fail(AuthInputIssue::MissingArchiveChecksum,"Authentication archive is missing or outside the selected Data directory: "+response.archivePath);
            File file(open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW));
            struct stat before{};
            if(file.descriptor<0||fstat(file.descriptor,&before)||!S_ISREG(before.st_mode)||before.st_size<0||
               uint64_t(before.st_size)>std::numeric_limits<uint32_t>::max())
                return fail(AuthInputIssue::MissingArchiveChecksum,"Authentication archive cannot be read as an original-size regular file: "+response.archivePath);
            OriginalFileChecksum checksum;
            std::array<uint8_t,65536> buffer{};
            uint64_t count=0;
            for(;;) {
                if(cancelled())return cancel();
                const auto received=read(file.descriptor,buffer.data(),buffer.size());
                if(received<0&&errno==EINTR)continue;
                if(received<0)return fail(AuthInputIssue::MissingArchiveChecksum,"Unable to read authentication archive: "+response.archivePath);
                if(received==0)break;
                count+=uint64_t(received);
                if(count>uint64_t(before.st_size))
                    return fail(AuthInputIssue::MissingArchiveChecksum,"Authentication archive changed during checksum preparation: "+response.archivePath);
                checksum.update(buffer.data(),size_t(received));
            }
            struct stat after{},named{};
            if(fstat(file.descriptor,&after)||stat(path.c_str(),&named)||count!=uint64_t(before.st_size)||
               !unchanged(before,after)||!unchanged(after,named))
                return fail(AuthInputIssue::MissingArchiveChecksum,"Authentication archive changed during checksum preparation: "+response.archivePath);
            supplied.archiveChecksums.emplace(response.archivePath,checksum.value());
            result.archives.push_back({response.archivePath,count,checksum.value()});
        }
        for(size_t i=0;i<plan.responses.size();++i) {
            if(cancelled())return cancel();
            supplied.clockSamples.push_back(options.clockSample?options.clockSample():currentClock());
        }
        if(cancelled())return cancel();
        result.assembly=assembleAuthenticationInputs(request,supplied);
        if(result.assembly.status!=AuthInputAssembly::Status::Ready)result.archives.clear();
        return result;
    }catch(const std::exception&) {
        // Resolver/OS failures must not echo arbitrary callback text or keys.
        return fail(AuthInputIssue::MissingArchiveChecksum,"Local authentication inputs could not be prepared");
    }
}
} // namespace bf::net
