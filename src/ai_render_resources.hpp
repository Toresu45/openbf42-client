// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_tail.hpp"
#include <array>
#include <list>
#include <memory>

namespace bf {
class RendererVertexBlock;
class RendererVertexBlockRuntime;
class AiRenderResources;

class AiLineRenderer {
    friend class AiRenderResources;
    uint32_t count_;
    uint8_t flag_;
    RendererVertexBlock* block_=nullptr;
    bool complete_=false;
    AiLineRenderer(uint32_t count,uint8_t flag):count_(count),flag_(flag){}
public:
    AiLineRenderer(const AiLineRenderer&)=delete;
    ~AiLineRenderer();
    uint32_t count()const{return count_;}
    uint8_t flag()const{return flag_;}
    RendererVertexBlock* block()const{return block_;}
    bool constructionComplete()const{return complete_;}
};
class AiCircleRenderer {
    friend class AiRenderResources;
    uint32_t count_;
    uint8_t flag_;
    RendererVertexBlock* block_=nullptr;
    bool complete_=false;
    AiCircleRenderer(uint32_t count,uint8_t flag):count_(count),flag_(flag){}
public:
    AiCircleRenderer(const AiCircleRenderer&)=delete;
    ~AiCircleRenderer();
    uint32_t count()const{return count_;}
    uint8_t flag()const{return flag_;}
    RendererVertexBlock* block()const{return block_;}
    bool constructionComplete()const{return complete_;}
};

// Concrete LineRenderer/CircleRenderer allocation owners. The actual published
// renderer is resolved separately at beginBlockCluster/createVertexBlock/end.
// Its runtime must outlive these resources, including host-only cleanup.
class AiRenderResources {
    friend class AiRenderUtil;
    std::function<RendererVertexBlockRuntime*()> publishedRenderer_;
    std::list<std::unique_ptr<AiLineRenderer>> lines_;
    std::list<std::unique_ptr<AiCircleRenderer>> circles_;
    RendererVertexBlockRuntime& renderer()const;
    void initializeBlock(RendererVertexBlock*& retained,uint32_t count);
public:
    explicit AiRenderResources(std::function<RendererVertexBlockRuntime*()>);
    AiRenderResources(const AiRenderResources&)=delete;
    ~AiRenderResources();
    AiLineRenderer* createLine(uint32_t,uint8_t);
    AiCircleRenderer* createCircle(uint32_t,uint8_t);
    void deleteLine(AiLineRenderer*);
    void deleteCircle(AiCircleRenderer*);
    AiDebugRendererResources debugBindings();
    size_t lineCount()const{return lines_.size();}
    size_t circleCount()const{return circles_.size();}
};

class AiDebugRendererOwner;
struct AiDebugRendererPublication {AiDebugRendererOwner* current=nullptr;};
// IAIDebugRenderer base publication plus the concrete derived lifetime. The
// published owner and actual state are visible before the first renderer
// resource query. Successful close clears the global unconditionally, after
// derived destruction; it is not conditional on still being current.
class AiDebugRendererOwner {
    AiDebugRendererPublication& publication_;
    AiRenderResources& resources_;
    std::unique_ptr<AiDebugRendererState> state_;
    AiDebugRendererState* constructing_=nullptr;
public:
    AiDebugRendererOwner(AiDebugRendererPublication&,AiRenderResources&);
    AiDebugRendererOwner(const AiDebugRendererOwner&)=delete;
    ~AiDebugRendererOwner();
    AiDebugRendererState* actualState()const{return state_?state_.get():constructing_;}
    bool constructionComplete()const{return bool(state_);}
    void close();
};

struct AiRenderUtilData {
    // The allocation is published before these fields are written. A null
    // block result leaves its slot unwritten in the original init function.
    std::optional<uint32_t> cursor;
    std::array<std::optional<RendererVertexBlock*>,8> vertexBlocks;
    std::optional<AiCircleRenderer*> circle;
    std::optional<AiLineRenderer*> line;
    bool initializationReturned=false;
};
// Actual AIRenderUtil::data publication and all retained init allocations.
// Repeated init retains the former allocation; original Main destruction does
// not release this data. Host cleanup is explicitly separate from retail
// shutdown and requires resources plus renderer runtime to remain alive.
class AiRenderUtil {
    AiRenderResources& resources_;
    AiRenderUtilData* published_=nullptr;
    std::list<std::unique_ptr<AiRenderUtilData>> allocations_;
    std::list<RendererVertexBlock*> retainedBlocks_;
    std::list<AiCircleRenderer*> retainedCircles_;
    std::list<AiLineRenderer*> retainedLines_;
public:
    explicit AiRenderUtil(AiRenderResources&);
    AiRenderUtil(const AiRenderUtil&)=delete;
    ~AiRenderUtil();
    int initialize();
    AiRenderUtilData* actualData()const{return published_;}
    size_t allocationCount()const{return allocations_.size();}
    // Host lifetime cleanup only: there is no recovered retail AIRenderUtil
    // shutdown entry. Do not call this from Main reset/destruction.
    void releaseHostResources();
};
}
