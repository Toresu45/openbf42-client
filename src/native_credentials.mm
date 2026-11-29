// SPDX-License-Identifier: GPL-3.0-or-later
#include "native_credentials.hpp"
#import <Foundation/Foundation.h>
#include <cerrno>
#include <fcntl.h>
#include <iostream>
#include <mutex>
#include <sys/file.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

namespace bf {namespace {
constexpr std::array<std::string_view,3> names={"Battlefield1942","RoadToRome","SecretWeaponsOfWWII"};
constexpr size_t maxFileBytes=4096;
std::mutex storeMutex;
struct SecretText {std::string value;~SecretText(){eraseCredentialText(value);}};
struct KeyValues {std::array<std::string,3> values;~KeyValues(){for(auto& key:values)eraseCredentialText(key);}};
struct Descriptor {int value=-1;explicit Descriptor(int fd):value(fd){}~Descriptor(){if(value>=0)close(value);}Descriptor(const Descriptor&)=delete;};
std::filesystem::path selectedPath(const std::filesystem::path& path){return path.empty()?gameKeyFilePath():path;}
std::string_view trim(std::string_view text){
    while(!text.empty()&&(text.front()==' '||text.front()=='\t'||text.front()=='\r'))text.remove_prefix(1);
    while(!text.empty()&&(text.back()==' '||text.back()=='\t'||text.back()=='\r'))text.remove_suffix(1);
    return text;
}
bool readValues(const std::filesystem::path& path,KeyValues& out,int32_t& status){
    Descriptor file(open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
    if(file.value<0){status=errno;return status==ENOENT;}
    struct stat info{};
    if(fstat(file.value,&info)){status=errno;return false;}
    if(!S_ISREG(info.st_mode)||info.st_uid!=geteuid()){status=EACCES;return false;}
    if(info.st_size<0||uint64_t(info.st_size)>maxFileBytes){status=EBADMSG;return false;}
    SecretText text;std::array<char,512> bytes{};
    for(;;){
        const auto count=read(file.value,bytes.data(),bytes.size());
        if(count<0){if(errno==EINTR)continue;status=errno;return false;}
        if(!count)break;
        text.value.append(bytes.data(),size_t(count));
        volatile char* clear=bytes.data();for(size_t i=0;i<bytes.size();++i)clear[i]=0;
        if(text.value.size()>maxFileBytes){status=EBADMSG;return false;}
    }
    std::array<bool,3> seen{};size_t begin=0;
    while(begin<text.value.size()){
        const auto newline=text.value.find('\n',begin);const auto end=newline==std::string::npos?text.value.size():newline;
        auto line=trim(std::string_view(text.value).substr(begin,end-begin));begin=end+1;
        if(line.empty()||line.front()=='#')continue;
        const auto equals=line.find('=');if(equals==std::string_view::npos){status=EBADMSG;return false;}
        const auto name=trim(line.substr(0,equals));size_t index=0;while(index<names.size()&&name!=names[index])++index;
        if(index==names.size()||seen[index]){status=EBADMSG;return false;}seen[index]=true;
        const auto value=trim(line.substr(equals+1));
        if(!value.empty()&&!normalizeGameKey(value,out.values[index])){status=EBADMSG;return false;}
    }
    status=0;return true;
}
bool writeValues(const std::filesystem::path& path,const KeyValues& keys,int32_t& status){
    SecretText contents;contents.value="# OpenBF42 CD keys\n";
    for(size_t i=0;i<names.size();++i){contents.value.append(names[i]);contents.value+='=';contents.value+=keys.values[i];contents.value+='\n';}
    std::string temporary=path.string()+".tmp.XXXXXX";
    Descriptor file(mkstemp(temporary.data()));if(file.value<0){status=errno;return false;}
    struct RemoveTemporary {const std::string& path;~RemoveTemporary(){unlink(path.c_str());}} remove{temporary};
    if(fchmod(file.value,0600)){status=errno;return false;}
    size_t offset=0;
    while(offset<contents.value.size()){
        const auto count=write(file.value,contents.value.data()+offset,contents.value.size()-offset);
        if(count<0){if(errno==EINTR)continue;status=errno;return false;}
        if(!count){status=EIO;return false;}offset+=size_t(count);
    }
    if(fsync(file.value)||rename(temporary.c_str(),path.c_str())){status=errno;return false;}
    status=0;return true;
}
}
std::filesystem::path gameKeyFilePath(){@autoreleasepool{
    NSString* support=NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,NSUserDomainMask,YES).firstObject;
    return std::filesystem::path(support.fileSystemRepresentation)/"OpenBF42"/"cdkeys.txt";
}}
void eraseCredentialText(std::string& text)noexcept{
    volatile char* p=text.empty()?nullptr:text.data();for(size_t i=0;i<text.size();++i)p[i]=0;text.clear();
}
bool normalizeGameKey(std::string_view input,std::string& output){
    eraseCredentialText(output);
    for(unsigned char c:input){
        if(c=='-'||c==' '||c=='\t'||c=='\r'||c=='\n')continue;
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z'))||output.size()>=39){eraseCredentialText(output);return false;}
        output.push_back(char(c>='a'&&c<='z'?c-'a'+'A':c));
    }
    return !output.empty();
}
bool saveGameKeys(const std::array<std::string_view,3>& input,int32_t& status,const std::filesystem::path& overridePath){
    KeyValues updates;bool any=false;
    for(size_t i=0;i<input.size();++i)if(!input[i].empty()){
        if(!normalizeGameKey(input[i],updates.values[i])){status=EINVAL;return false;}any=true;
    }
    const auto path=selectedPath(overridePath);std::lock_guard<std::mutex> guard(storeMutex);
    std::error_code error;const auto directory=path.parent_path().empty()?std::filesystem::path("."):path.parent_path();
    const bool created=std::filesystem::create_directories(directory,error);
    if(error){status=error.value();return false;}
    if(created&&chmod(directory.c_str(),0700)){status=errno;return false;}
    const auto lockPath=path.string()+".lock";Descriptor lock(open(lockPath.c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600));
    if(lock.value<0){status=errno;return false;}
    struct stat info{};
    if(fstat(lock.value,&info)){status=errno;return false;}
    if(!S_ISREG(info.st_mode)||info.st_uid!=geteuid()){status=EACCES;return false;}
    if(fchmod(lock.value,0600)){status=errno;return false;}
    while(flock(lock.value,LOCK_EX)){if(errno!=EINTR){status=errno;return false;}}
    KeyValues stored;if(!readValues(path,stored,status))return false;
    if(!any)return true;
    for(size_t i=0;i<names.size();++i)if(!updates.values[i].empty())stored.values[i].swap(updates.values[i]);
    return writeValues(path,stored,status);
}
bool saveGameKey(SavedGameKey key,std::string_view input,int32_t& status,const std::filesystem::path& path){
    const auto index=static_cast<size_t>(key);
    if(index>=names.size()||input.empty()){status=EINVAL;return false;}
    std::array<std::string_view,3> inputs{};inputs[index]=input;return saveGameKeys(inputs,status,path);
}
bool savedGameKeyExists(SavedGameKey key,int32_t& status,const std::filesystem::path& overridePath){
    const auto index=static_cast<size_t>(key);if(index>=names.size()){status=EINVAL;return false;}
    KeyValues stored;if(!readValues(selectedPath(overridePath),stored,status))return false;
    if(stored.values[index].empty()){status=ENOENT;return false;}status=0;return true;
}
bool loadSavedAuthCredentials(net::SessionAuthCredentials& out,int32_t& status,const std::filesystem::path& overridePath){
    KeyValues stored;if(!readValues(selectedPath(overridePath),stored,status))return false;
    net::SessionAuthCredentials loaded;
    for(size_t i=0;i<stored.values.size();++i)if(!loaded.set(static_cast<net::AuthCredentialKind>(i),stored.values[i])){status=EBADMSG;return false;}
    out=std::move(loaded);return true;
}
int importGameKeysFromStdin(){
    struct HiddenInput {
        termios prior{};bool restore=false;
        HiddenInput(){if(isatty(STDIN_FILENO)&&tcgetattr(STDIN_FILENO,&prior)==0){
            auto hidden=prior;hidden.c_lflag&=~ECHO;restore=tcsetattr(STDIN_FILENO,TCSAFLUSH,&hidden)==0;}}
        ~HiddenInput(){if(restore)tcsetattr(STDIN_FILENO,TCSAFLUSH,&prior);}
    } hiddenInput;
    if(isatty(STDIN_FILENO)&&!hiddenInput.restore){std::cerr<<"Unable to hide key input.\n";return 1;}
    std::cout<<"Local key entry ready; input is hidden.\n"<<std::flush;
    KeyValues keys;bool valid=true;
    for(auto& key:keys.values){SecretText input;if(!std::getline(std::cin,input.value))valid=false;
        if(!normalizeGameKey(input.value,key))valid=false;}
    int32_t status=EINVAL;
    if(valid)valid=saveGameKeys({keys.values[0],keys.values[1],keys.values[2]},status);
    if(!valid){std::cerr<<"Unable to save the local game-key file (status "<<status<<").\n";return 1;}
    std::cout<<"Saved all three game keys in the OpenBF42 local text file.\n";return 0;
}
int checkSavedGameKeys(){
    int32_t status=0;net::SessionAuthCredentials credentials;
    if(!loadSavedAuthCredentials(credentials,status)||
       credentials.get(net::AuthCredentialKind::Battlefield1942).empty()||
       credentials.get(net::AuthCredentialKind::RoadToRome).empty()||
       !savedGameKeyExists(SavedGameKey::SecretWeapons,status)){
        std::cerr<<"Saved game keys are unavailable (status "<<status<<").\n";return 1;}
    std::cout<<"All three saved keys are available; authentication keys reloaded.\n";return 0;
}
}
