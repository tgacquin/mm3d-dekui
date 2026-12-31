// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#pragma once

#include <string>
#include "common/file_util.h"

namespace ControllerChoice {

// Ordre du menu : 0 automatique, 1 Xbox, 2 PlayStation, 3 original, 4 Steam.
inline constexpr const char* NAMES[] = {"auto", "xbox", "ps", "original", "steam"};

inline std::string FilePath() {
    return FileUtil::GetUserPath(FileUtil::UserPath::LoadDir) + "manette.txt";
}

inline int Read() {
    std::string text;
    FileUtil::ReadFileToString(true, FilePath(), text);
    text = text.substr(0, text.find_first_of(" \r\n"));
    for (int i = 0; i < 5; ++i) {
        if (text == NAMES[i]) {
            return i;
        }
    }
    return 0;
}

inline void Write(int choice) {
    FileUtil::WriteStringToFile(true, FilePath(), NAMES[choice]);
}

} // namespace ControllerChoice
