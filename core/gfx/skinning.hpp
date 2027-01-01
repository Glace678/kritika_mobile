#pragma once
#include "core/contracts/i_platform_mem.hpp"
#include <array>
#include <cmath>
#include <span>

namespace kritika::gfx {
inline constexpr std::size_t max_bones=512;
struct Mat4x3 final {
    // Three rows, each containing xyz linear coefficients and translation.
    std::array<float,12> row{1,0,0,0, 0,1,0,0, 0,0,1,0};
    [[nodiscard]] constexpr Vec3 point(Vec3 v) const noexcept {
        return {row[0]*v.x+row[1]*v.y+row[2]*v.z+row[3],
                row[4]*v.x+row[5]*v.y+row[6]*v.z+row[7],
                row[8]*v.x+row[9]*v.y+row[10]*v.z+row[11]};
    }
    [[nodiscard]] constexpr Vec3 direction(Vec3 v) const noexcept {
        return {row[0]*v.x+row[1]*v.y+row[2]*v.z,
                row[4]*v.x+row[5]*v.y+row[6]*v.z,
                row[8]*v.x+row[9]*v.y+row[10]*v.z};
    }
};
struct SkinWeights final {std::array<u16,4> bone{}; std::array<float,4> weight{1,0,0,0};};
[[nodiscard]] inline bool finite(Vec3 p) noexcept {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);
}
class SkinningPalette final {
public:
    [[nodiscard]] Status assign(std::span<const Mat4x3> matrix) noexcept {
        if(matrix.empty()) return {Error::invalid_argument};
        if(matrix.size()>max_bones) return {Error::insufficient_capacity};
        for(const auto& m: matrix) for(float c:m.row)
            if(!std::isfinite(c)) return {Error::invalid_argument};
        for(std::size_t i=0;i<matrix.size();++i) data_[i]=matrix[i];
        count_=matrix.size();
        return {};
    }
    [[nodiscard]] std::size_t size() const noexcept {return count_;}
    [[nodiscard]] std::span<const Mat4x3> matrices() const noexcept {return {data_.data(),count_};}
    [[nodiscard]] Result<Vec3> skin_point(Vec3 p,const SkinWeights& w) const noexcept {
        return blend(p,w,false);
    }
    [[nodiscard]] Result<Vec3> skin_direction(Vec3 d,const SkinWeights& w) const noexcept {
        return blend(d,w,true);
    }
private:
    [[nodiscard]] Result<Vec3> blend(Vec3 p,const SkinWeights& w,bool direction) const noexcept {
        if(!finite(p)) return {{},Error::invalid_argument};
        if(count_==0) return {{},Error::invalid_state};
        float total=0;
        Vec3 result{};
        for(std::size_t i=0;i<w.weight.size();++i) {
            const float a=w.weight[i];
            if(!std::isfinite(a)||a<0||a>1) return {{},Error::invalid_argument};
            if(a==0) continue; // Empty influences never dereference index.
            if(w.bone[i]>=count_) return {{},Error::invalid_handle};
            total+=a;
            const auto v=direction?data_[w.bone[i]].direction(p):data_[w.bone[i]].point(p);
            result.x+=v.x*a; result.y+=v.y*a; result.z+=v.z*a;
        }
        if(std::abs(total-1.f)>1e-4f||!finite(result)) return {{},Error::invalid_argument};
        return {result,Error::ok};
    }
    std::array<Mat4x3,max_bones> data_{};
    std::size_t count_{};
};
static_assert(sizeof(Mat4x3)==12*sizeof(float));
} // namespace kritika::gfx
