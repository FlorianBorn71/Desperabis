#pragma once

#include <filesystem>

namespace ApplicationPaths
{
    inline std::filesystem::path UserDataDirectory(const std::filesystem::path& executable)
    {
        auto directory = executable.parent_path();
        const auto platform = directory.parent_path();
        const auto renderer = platform.parent_path();
        const auto build = renderer.parent_path();
        if ((directory.filename() == L"Debug" || directory.filename() == L"Release") &&
            platform.filename() == L"x64" && renderer.filename() == L"DX11" && build.filename() == L"_build")
        {
            return build.parent_path() / L"Bin";
        }
        if (directory.filename() == L"Debug") { return directory.parent_path(); }
        return directory;
    }
}
