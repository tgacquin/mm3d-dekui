// g++ -std=c++20 -Isrc tools/mm3d/hint_stone_check.cpp && ./a.out
#undef NDEBUG
#include <cassert>
#include "mm3d/hint_stone.h"
int main() {
    using namespace MM3D::HintStone;
    assert(!UseOriginal("/scenes/z2_insidetower_info.zsi"));
    Initialize(true);
    assert(UseOriginal("/scenes/z2_insidetower_info.zsi"));
    assert(UseOriginal("/scenes/z2_insidetower_0_info.zsi"));
    assert(!UseOriginal("/scenes/z2_insidetower_1_info.zsi"));
    assert(!UseOriginal("/layout/Joker.gar"));
    Initialize(false); // Menu changes wait for a restart.
    assert(UseOriginal("/scenes/z2_insidetower_info.zsi"));
}
