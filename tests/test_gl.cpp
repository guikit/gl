#include "guikit/gl.hpp"
#include "../src/guikit/gl/image_mipmap.hpp"
#include "keel/keel.h"
#include "keel/math.h"
#include "keel/memory_diag.h"

namespace {

keel::i32 g_failures = 0;

void Check(bool cond, keel::StringRef msg) {
    if (!cond) {
        keel::eprintln("[FAIL] test_gl: {}", msg);
        ++g_failures;
    }
}

void* NullProcLoader(const char*) noexcept {
    return nullptr;
}

} // namespace

int main() {
    keel::LeakCheckScope leakCheck("test_gl");

    // 1. Null / failing GL loader guards
    {
        guikit::gl::GlEs3Canvas nullCanvas(nullptr, false);
        Check(!nullCanvas.IsInitialized(), "null procLoader leaves GlEs3Canvas uninitialized");
        Check(nullCanvas.SupportsRoundedClip(), "SupportsRoundedClip reports true");

        guikit::gl::GlEs3Canvas failCanvas(&NullProcLoader, false);
        Check(!failCanvas.IsInitialized(), "failing procLoader leaves GlEs3Canvas uninitialized");

        auto factoryNull = guikit::gl::CreateGlEs3Canvas(nullptr, false);
        Check(!factoryNull, "CreateGlEs3Canvas(nullptr) returns null");

        auto factoryFail = guikit::gl::CreateGlEs3Canvas(&NullProcLoader, false);
        Check(!factoryFail, "CreateGlEs3Canvas(&NullProcLoader) returns null");
    }

    // 2. Linear-light premultiplied mipmap generation tests
    {
        using guikit::gl::mipmap_detail::BuildPremultipliedMipChain;
        using guikit::gl::mipmap_detail::PackRgba;

        // 2a. Power-of-two (16x16) -> 5 levels (16, 8, 4, 2, 1) and opaque bit-exact level 0
        keel::Array<keel::u32> pot;
        pot.resize(16u * 16u);
        for (keel::u32 i = 0u; i < 16u * 16u; ++i) {
            pot[i] = PackRgba(93u, 95u, 236u, 255u);
        }
        const auto potMips = BuildPremultipliedMipChain(pot.as_ref(), 16u, 16u);
        Check(potMips.size() == 5u, "POT mip count == 5");
        if (potMips.size() == 5u) {
            Check(potMips[0].width == 16u && potMips[0].height == 16u, "POT mip[0] 16x16");
            Check(potMips[1].width == 8u && potMips[1].height == 8u, "POT mip[1] 8x8");
            Check(potMips[2].width == 4u && potMips[2].height == 4u, "POT mip[2] 4x4");
            Check(potMips[3].width == 2u && potMips[3].height == 2u, "POT mip[3] 2x2");
            Check(potMips[4].width == 1u && potMips[4].height == 1u, "POT mip[4] 1x1");
            Check(potMips[0].premulRgba[0] == PackRgba(93u, 95u, 236u, 255u), "POT opaque level 0 bit-exact");
        }

        // 2b. Odd NPOT (7x5) -> 3 levels (7x5, 3x2, 1x1)
        keel::Array<keel::u32> npot;
        npot.resize(7u * 5u);
        for (keel::u32 i = 0u; i < 7u * 5u; ++i) {
            npot[i] = ((i & 1u) == 0u) ? PackRgba(255u, 255u, 255u, 255u) : PackRgba(40u, 80u, 200u, 128u);
        }
        const auto npotMips = BuildPremultipliedMipChain(npot.as_ref(), 7u, 5u);
        Check(npotMips.size() == 3u, "NPOT mip count == 3");
        if (npotMips.size() == 3u) {
            Check(npotMips[0].width == 7u && npotMips[0].height == 5u, "NPOT mip[0] 7x5");
            Check(npotMips[1].width == 3u && npotMips[1].height == 2u, "NPOT mip[1] 3x2");
            Check(npotMips[2].width == 1u && npotMips[2].height == 1u, "NPOT mip[2] 1x1");
            for (const auto& lv : npotMips) {
                for (keel::u32 px : lv.premulRgba) {
                    const keel::u8 r = keel::as<keel::u8>(px & 0xFFu);
                    const keel::u8 g = keel::as<keel::u8>((px >> 8u) & 0xFFu);
                    const keel::u8 b = keel::as<keel::u8>((px >> 16u) & 0xFFu);
                    const keel::u8 a = keel::as<keel::u8>((px >> 24u) & 0xFFu);
                    Check(r <= a && g <= a && b <= a, "NPOT mip premultiplied invariant");
                }
            }
        }

        // 2c. Half opaque indigo + half transparent black -> no black halo when unpremultiplied
        keel::Array<keel::u32> edge;
        edge.resize(2u * 2u);
        edge[0] = PackRgba(93u, 95u, 236u, 255u);
        edge[1] = PackRgba(93u, 95u, 236u, 255u);
        edge[2] = PackRgba(0u, 0u, 0u, 0u);
        edge[3] = PackRgba(0u, 0u, 0u, 0u);
        const auto edgeMips = BuildPremultipliedMipChain(edge.as_ref(), 2u, 2u);
        Check(edgeMips.size() == 2u, "edge mip count == 2");
        if (edgeMips.size() == 2u) {
            const keel::u32 p = edgeMips[1].premulRgba[0];
            const keel::u8 r = keel::as<keel::u8>(p & 0xFFu);
            const keel::u8 g = keel::as<keel::u8>((p >> 8u) & 0xFFu);
            const keel::u8 b = keel::as<keel::u8>((p >> 16u) & 0xFFu);
            const keel::u8 a = keel::as<keel::u8>((p >> 24u) & 0xFFu);
            Check(a >= 127u && a <= 129u, "edge mip alpha ~128");
            const keel::f32 af = keel::as<keel::f32>(a) / 255.0f;
            const keel::i32 ur = keel::as<keel::i32>(keel::floor(keel::as<keel::f32>(r) / af + 0.5f));
            const keel::i32 ug = keel::as<keel::i32>(keel::floor(keel::as<keel::f32>(g) / af + 0.5f));
            const keel::i32 ub = keel::as<keel::i32>(keel::floor(keel::as<keel::f32>(b) / af + 0.5f));
            Check(keel::abs(ur - 93) <= 2, "edge mip unpremul R");
            Check(keel::abs(ug - 95) <= 2, "edge mip unpremul G");
            Check(keel::abs(ub - 236) <= 2, "edge mip unpremul B");
            Check(r <= a && g <= a && b <= a, "edge mip premultiplied invariant");
        }

        // 2d. White/black checkerboard -> linear-light 0.5 average encodes to sRGB ~188 (not 128)
        keel::Array<keel::u32> checker;
        checker.resize(2u * 2u);
        checker[0] = PackRgba(255u, 255u, 255u, 255u);
        checker[1] = PackRgba(0u, 0u, 0u, 255u);
        checker[2] = PackRgba(0u, 0u, 0u, 255u);
        checker[3] = PackRgba(255u, 255u, 255u, 255u);
        const auto checkerMips = BuildPremultipliedMipChain(checker.as_ref(), 2u, 2u);
        Check(checkerMips.size() == 2u, "checker mip count == 2");
        if (checkerMips.size() == 2u) {
            const keel::u32 p = checkerMips[1].premulRgba[0];
            const keel::u8 r = keel::as<keel::u8>(p & 0xFFu);
            const keel::u8 g = keel::as<keel::u8>((p >> 8u) & 0xFFu);
            const keel::u8 b = keel::as<keel::u8>((p >> 16u) & 0xFFu);
            const keel::u8 a = keel::as<keel::u8>((p >> 24u) & 0xFFu);
            Check(a == 255u, "checker mip alpha == 255");
            Check(r >= 186u && r <= 190u, "checker mip linear R ~188");
            Check(g >= 186u && g <= 190u, "checker mip linear G ~188");
            Check(b >= 186u && b <= 190u, "checker mip linear B ~188");
        }
    }

    if (g_failures == 0) {
        keel::println("[PASS] test_gl (all tests passed)");
        return 0;
    }
    keel::eprintln("[FAIL] test_gl had {} failure(s)", g_failures);
    return 1;
}
