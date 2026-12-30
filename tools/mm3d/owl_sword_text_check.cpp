// SPDX-License-Identifier: GPL-2.0-or-later
// Run with a game or translation GMSG. Optional --unchanged for the Polish pack.
#define main ExistingTextChecks
#include "single_screen_text_check.cpp"
#undef main

int main(int argc, char** argv) {
    assert(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--unchanged"));
    const auto original = Load(argv[1]);
    Memory m(original);
    constexpr U32 id = MM3D::OwlSword::WaterfallId;
    const auto entry = m.Entry(id);
    assert(entry && m.Entry(0xc00));
    const auto start = *m.Read(entry + 12), end = start + *m.Read(entry + 16);
    MM3D::OwlSword::enabled = true;
    Apply(m, Memory::Self, 0xc00);
    assert(m.data == original && !m.writes);
    const bool known = Apply(m, Memory::Self, id);
    if (argc == 3) {
        assert(!known && !m.writes && m.data == original);
        return 0;
    }
    assert(known && m.data != original);
    for (unsigned i = 0; i < original.size(); ++i)
        if (i < start || i >= end)
            assert(m.data[i] == original[i]);
    m.writes = 0;
    assert(Apply(m, Memory::Self, id) && m.writes == 0);
    MM3D::OwlSword::enabled = false;
    assert(Apply(m, Memory::Self, id) && m.data == original);
    MM3D::OwlSword::enabled = true;
    m.data[start] ^= 1;
    m.writes = 0;
    assert(!Apply(m, Memory::Self, id) && !m.writes);
}
