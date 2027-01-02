#pragma once

#include <string>
#include "common/file_util.h"

namespace ControllerChoice {

inline constexpr const char* NAMES[] = {"auto", "xbox", "ps", "steam", "original"};

inline std::string FilePath() {
    return FileUtil::GetUserPath(FileUtil::UserPath::LoadDir) + "controller_icons.txt";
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

}
