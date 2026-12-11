// SPDX-License-Identifier: GPL-2.0-or-later
#define main ExistingInventoryChecks
#include "native_inventory_check.cpp"
#undef main
int main() {
    PromptLocalizationChecks<Memory>();
    NotebookPromptChecks();
}
