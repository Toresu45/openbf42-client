// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <array>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <vector>
namespace bf {
struct AiSenseDirectionPair {
    int first=0,second=0;
    float firstScore=0,secondScore=0;
};
// Concrete helper0x6f87ec, with loader-initialized cardinal/diagonal vectors.
// Failure leaves the output untouched; the camera's vertical component is unused.
bool originalAiSenseDirectionPair(simd::float3 forward,AiSenseDirectionPair&);
// BotMain+264 holds the backing address of a reserved vector; its count and
// capacity are distinct words at +268/+26c. Keep the host allocation separate
// from any PPC lfs/fmuls/stfs that treats the *address word* as binary32.
class AiSenseScratchVector {
public:
    struct Product {uint32_t multiplierBits;size_t repetitions;};
    AiSenseScratchVector()=default;
    AiSenseScratchVector(const AiSenseScratchVector&)=delete;
    AiSenseScratchVector& operator=(const AiSenseScratchVector&)=delete;
    void reserve(size_t);
    bool empty()const{return allocation_.empty();}
    size_t capacity()const{return allocation_.capacity();}
    // Required before an original operation dereferences or frees the backing
    // pointer. Host cleanup of the native simulation is a distinct operation.
    const uint32_t* data()const;
    void multiplyAddressWord(float);
    const std::vector<Product>& addressProducts()const{return products_;}
private:
    std::vector<uint32_t> allocation_;
    std::vector<Product> products_;
};
struct AiSenseDirectionsState {
    std::array<float,8> ages{}; // BotMain+240..25c, constructor=0
    float lastTime=-100.f;     // BotMain+260, constructor constant0x8f0080
    AiSenseScratchVector scratch; // BotMain constructor reserves 256 at its original allocation point
};
struct AiSenseDirectionServices {
    // Current table[row*18 + column*8] angle, read before camera and clocks.
    std::function<float()> currentAngle;
    // Actual AIPlayer cameraTransformation forward, copied before nine clocks.
    std::function<simd::float3()> cameraForward;
    std::function<double()> aiTime; // IAITimer virtual+8, never CPU budget time
};
// A raw negative wrap in the retail instructions can address BotMain+264,
// beyond these eight ages and lastTime. A bare directions state without the
// original backing allocation stops at that access. A constructed BotMain
// stores its ordered pointer-word operations on its own scratch vector.
class AiSenseDirectionBoundsError : public std::runtime_error {
public:
    uint32_t offset;
    float factor;
    AiSenseDirectionBoundsError(uint32_t,float);
};
// Concrete updateSensingQuads0x705e44. False means the original horizontal
// direction helper rejected a zero/near-zero vector, after all clock updates.
// A bounds exception is an unresolved original context boundary, not success.
bool originalAiUpdateSensingDirections(AiSenseDirectionsState&,const AiSenseDirectionServices&);
}
