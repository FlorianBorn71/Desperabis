// GenerateBuiltInCpps.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include "pch.h"

#include <iostream>
#include <IO/BuiltInCppGenerator.h>

int main(int argc, char** argv)
{
    if (argc == 4 && std::string_view(argv[1]) == "--samples")
    {
        const std::filesystem::path source = argv[2];
        std::vector<std::filesystem::path> files;
        std::vector<std::string> names;
        files.push_back(source / "S_TAB.PRB");
        names.push_back("SAMP\\S_TAB.PRB");
        for (const int track : {1, 6, 10, 11, 14, 20})
        {
            const auto name = "MUSIC" + std::to_string(track) + ".WAV";
            files.push_back(source / name);
            names.push_back("SAMP\\" + name);
        }
        for (int sample = 1; sample <= 129; ++sample)
        {
            const auto name = "SOUND" + std::to_string(sample) + ".SMP";
            files.push_back(source / name);
            names.push_back("SAMP\\" + name);
        }
        BuiltInCppFileGenerator::GenerateCpp(argv[3], "RegisterFiles_BuiltInSAMP", files, names);
        return 0;
    }
    std::filesystem::path cwd = std::filesystem::current_path();

    //////////////////////////////////////////////////////////////////////
    // Shared Desp files
    //////////////////////////////////////////////////////////////////////
    if (false)
    {
#define ADD_ASSETFOLDER(folder)						\
            std::cout << "Generate "folder"\n";     \
            BuiltInCppFileGenerator::GenerateCpp(	\
				outPath / "BuiltIn"folder".cpp",    \
				"RegisterFiles_BuiltIn"folder,		\
				assetpath / folder,				    \
				assetRootPath						\
				);

        std::filesystem::path outPath = cwd;
        outPath.append("..\\SharedSource\\IO\\builtin");
        assert(std::filesystem::exists(outPath));
        std::filesystem::path assetpath = cwd;
        assetpath.append("..\\..\\..\\Data\\SourceAssets\\Original");
        std::string assetRootPath = assetpath.lexically_normal().string();

        ADD_ASSETFOLDER("ANIMS");
        ADD_ASSETFOLDER("GRAFIK");
        ADD_ASSETFOLDER("LEVEL");
        ADD_ASSETFOLDER("VEKT");
        //ADD_ASSETFOLDER("SAMP");

    }

    //////////////////////////////////////////////////////////////////////
    // DX11 CSO (Release)
    //////////////////////////////////////////////////////////////////////
    if (true)
    {
        std::cout << "Generate DX11 Shaders\n";
        // shaders:
        std::filesystem::path csoPath = cwd;
		csoPath.append("..\\AdditionalAssets\\shaderbins");
        std::filesystem::path cppOutPath = cwd;
        cppOutPath.append("..\\SharedSource\\DX11");
		assert(std::filesystem::exists(cppOutPath));
        assert(std::filesystem::exists(csoPath));

		std::vector<std::filesystem::path> listOfFiles;
		std::vector<std::string> outFiles;
        listOfFiles.push_back(csoPath / "StandardGeometry_VS.cso"); outFiles.push_back("StandardGeometry_VS.cso");
        listOfFiles.push_back(csoPath / "StandardGeometry_PS.cso"); outFiles.push_back("StandardGeometry_PS.cso");
        listOfFiles.push_back(csoPath / "ShadowDepth_VS.cso"); outFiles.push_back("ShadowDepth_VS.cso");
        listOfFiles.push_back(csoPath / "ShadowDepth_PS.cso"); outFiles.push_back("ShadowDepth_PS.cso");
        listOfFiles.push_back(csoPath / "Text_VS.cso"); outFiles.push_back("Text_VS.cso");
        listOfFiles.push_back(csoPath / "Text_PS.cso"); outFiles.push_back("Text_PS.cso");
        listOfFiles.push_back(csoPath / "DistortedSphere_PS.cso"); outFiles.push_back("DistortedSphere_PS.cso");
        listOfFiles.push_back(csoPath / "MirrorReceiver_VS.cso"); outFiles.push_back("MirrorReceiver_VS.cso");
        listOfFiles.push_back(csoPath / "MirrorReceiver_PS.cso"); outFiles.push_back("MirrorReceiver_PS.cso");
        listOfFiles.push_back(csoPath / "Corona_VS.cso"); outFiles.push_back("Corona_VS.cso");
        listOfFiles.push_back(csoPath / "Corona_PS.cso"); outFiles.push_back("Corona_PS.cso");
        listOfFiles.push_back(csoPath / "Corona_GS.cso"); outFiles.push_back("Corona_GS.cso");
		listOfFiles.push_back(csoPath / "InFlames_VS.cso"); outFiles.push_back("InFlames_VS.cso");
		listOfFiles.push_back(csoPath / "InFlames_PS.cso"); outFiles.push_back("InFlames_PS.cso");

        BuiltInCppFileGenerator::GenerateCpp(
            cppOutPath / "BuiltInShaders_Release.cpp",
            "RegisterFiles_BuiltInShaders",
            listOfFiles,
            outFiles
        );
    }

    //////////////////////////////////////////////////////////////////////
    // Additional textures and strings (renderer-independent)
    //////////////////////////////////////////////////////////////////////
    if (true)
    {
        const auto additionalAssetPath = cwd / "..\\AdditionalAssets";
        const auto cppOutPath = cwd / "..\\SharedSource\\IO\\builtin";
        assert(std::filesystem::exists(additionalAssetPath));
        assert(std::filesystem::exists(cppOutPath));

        std::cout << "Generate Textures\n";
        const std::vector<std::filesystem::path> textures{
            additionalAssetPath / "textures\\water-normal.dds",
            additionalAssetPath / "textures\\mainlens.dds",
            additionalAssetPath / "textures\\flare13.dds" };
        const std::vector<std::string> textureNames{
            "textures/water-normal.dds", "textures/mainlens.dds", "textures/flare13.dds" };
        BuiltInCppFileGenerator::GenerateCpp(
            cppOutPath / "BuiltInTextures.cpp", "RegisterFiles_BuiltInTextures", textures, textureNames);

        std::cout << "Generate Strings\n";
        const std::vector<std::filesystem::path> strings{ additionalAssetPath / "Strings.json" };
        const std::vector<std::string> stringNames{ "Strings.json" };
        BuiltInCppFileGenerator::GenerateCpp(
            cppOutPath / "BuiltInStrings.cpp", "RegisterFiles_BuiltInStrings", strings, stringNames);
    }

    //////////////////////////////////////////////////////////////////////
    // Map icons
    //////////////////////////////////////////////////////////////////////
    if (true)
    {
        std::cout << "Generate MapIcons\n";
        std::filesystem::path additionalAssetPath = cwd;
        additionalAssetPath.append("..\\AdditionalAssets");
        std::filesystem::path cppOutPath = cwd;
        cppOutPath.append("..\\SharedSource\\IO\\builtin");
        assert(std::filesystem::exists(additionalAssetPath));
        assert(std::filesystem::exists(cppOutPath));

        std::vector<std::filesystem::path> listOfFiles;
        std::vector<std::string> outFiles;
        listOfFiles.push_back(additionalAssetPath / "textures/mapicons/key.tga"); outFiles.push_back("textures/mapicons/key.tga");
        listOfFiles.push_back(additionalAssetPath / "textures/mapicons/medicine.tga"); outFiles.push_back("textures/mapicons/medicine.tga");
        listOfFiles.push_back(additionalAssetPath / "textures/mapicons/gold.tga"); outFiles.push_back("textures/mapicons/gold.tga");
        listOfFiles.push_back(additionalAssetPath / "textures/mapicons/fireballs.tga"); outFiles.push_back("textures/mapicons/fireballs.tga");
        listOfFiles.push_back(additionalAssetPath / "textures/mapicons/stone.tga"); outFiles.push_back("textures/mapicons/stone.tga");

        BuiltInCppFileGenerator::GenerateCpp(
            cppOutPath / "BuiltInMapIcons.cpp",
            "RegisterFiles_BuiltInMapIcons",
            listOfFiles,
            outFiles
        );
    }

    //////////////////////////////////////////////////////////////////////
    // OpenGL
    //////////////////////////////////////////////////////////////////////
    if (false)
    {
        std::cout << "Generate OpenGL shaders\n";
        std::filesystem::path openglPath = cwd;
        openglPath.append("..\\SharedSource\\OpenGL");
        std::string openGlRootPath = openglPath.lexically_normal().string();
        std::filesystem::path outPathShaders = cwd;
        outPathShaders.append("..\\SharedSource\\OpenGL");

        BuiltInCppFileGenerator::GenerateCpp(
            outPathShaders / "BuiltInShaders.cpp",
            "RegisterFiles_BuiltInShaders",
            openglPath / "shaders",
            openGlRootPath
        );
    }


    std::cout << "All done.\n";
}
