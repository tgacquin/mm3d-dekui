// Licensed under GPLv2 or any later version.
// Refer to the license.txt file included.

#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "video_core/custom_textures/custom_tex_manager.h"

using namespace VideoCore;

TEST_CASE("Deferred texture uploads follow surface lifetime and mip order", "[custom_uploads]") {
    Material base{}, mip{};
    base.state = DecodeState::Pending;
    mip.state = DecodeState::Decoded;
    CustomUploadQueue queue;
    std::vector<int> submitted;
    const auto add = [&](u32 slot, PAddr addr, Material& material, int value) {
        queue.Push({SurfaceId{slot}, addr, addr + 16, &material, [&material] { return material.hash; }, [&, value] {
            submitted.push_back(value);
            return true;
        }});
    };

    add(2, 0, base, 1);
    add(2, 16, mip, 2);
    add(3, 16, mip, 3);
    queue.Process(8);
    REQUIRE(submitted == std::vector<int>{3});

    SECTION("a decoded mip waits for the allocation from the base texture") {
        base.state = DecodeState::Decoded;
        queue.Process(1);
        REQUIRE(submitted == std::vector<int>{3, 1});
        queue.Process(8);
        REQUIRE(submitted == std::vector<int>{3, 1, 2});
    }
    SECTION("invalidating a mip cancels only its own pending upload") {
        queue.Cancel(SurfaceId{2}, 20, 21);
        base.state = DecodeState::Decoded;
        queue.Process(8);
        REQUIRE(submitted == std::vector<int>{3, 1});
    }
    SECTION("reusing a surface slot cannot submit its former texture") {
        queue.Cancel(SurfaceId{2}, 0, 32);
        add(2, 0, mip, 4);
        base.state = DecodeState::Decoded;
        queue.Process(8);
        REQUIRE(submitted == std::vector<int>{3, 4});
    }
    SECTION("clearing the cache cancels outstanding uploads") {
        queue.Clear();
        base.state = DecodeState::Decoded;
        queue.Process(8);
        REQUIRE(submitted == std::vector<int>{3});
    }
}

TEST_CASE("A deferred replacement still matches the guest texture when submitted", "[custom_uploads]") {
    CustomUploadQueue queue;
    Material replacement{};
    replacement.state = DecodeState::Pending;
    replacement.hash = 123;
    std::optional<u64> source_hash = replacement.hash;
    bool submitted = false;
    queue.Push({SurfaceId{2}, 0, 16, &replacement, [&] { return source_hash; }, [&] {
        submitted = true;
        return true;
    }});
    queue.Process(8);

    SECTION("a different texture now occupies the same address") {
        source_hash = 456;
    }
    SECTION("the source is no longer readable") {
        source_hash.reset();
    }
    SECTION("the original texture is still there") {}

    replacement.state = DecodeState::Decoded;
    queue.Process(8);
    REQUIRE(submitted == (source_hash == replacement.hash));
}

TEST_CASE("Custom mip dimensions and format must match the allocated image", "[custom_uploads]") {
    Material base{}, mip{};
    base.width = 512;
    base.height = 256;
    mip.width = 256;
    mip.height = 128;
    REQUIRE(base.AcceptsMip(mip, 1));
    REQUIRE_FALSE(base.AcceptsMip(mip, 2));
    mip.format = CustomPixelFormat::BC1;
    REQUIRE_FALSE(base.AcceptsMip(mip, 1));
}
