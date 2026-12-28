# Build / 基米包兼容版构建

## DLL

Windows x64、MSVC、CMake 3.21+：

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

输出 `build/Release/RevenantFamilyCombo.dll`。通过 FetchContent 固定 MinHook 版本，亦可指定 `-DFETCHCONTENT_SOURCE_DIR_MINHOOK=<本地同版本目录>`。本分支不定义 REVENANT_VANILLA_SYNC，不构建独立 ME3 Bridge。源代码与原 12 月 25 日构建使用的 ComboSummon.cpp 和 211 项 ComboVariants.inc 一致。

## 生成内容（单独进行）

需要 PowerShell 7、对应版本的 Smithbox 工具目录（Andre.SoulsFormats.dll、Oodle DLL、NR paramdefs）、合法取得的游戏原始 regulation，以及 **基米包 2.8.2 Preview 8** 的基础 MOD 目录（包含 regulation.bin、script/talk/m10_00_00_00.talkesdbnd.dcx、msg/zhocn/menu_dlc01.msgbnd.dcx）。不要直接向游戏目录写入。

```powershell
pwsh -File tools/Build-KimiContent.ps1 -BaseMod "<Preview8-mod>" -GameRegulation "<vanilla-regulation.bin>" -Smithbox "<Smithbox目录>"
```

脚本基于历史构建步骤、原始 133 项名单与 211 项发布目标名单，生成至 `out/kimi-content/`。生成后逐条对照原选项 label、AI、spawnIds，再重建拼音分组菜单。用正确版本基底、DLL 和内容包配套测试后再分发。不要以 Preview 9 代替 Preview 8 声称复现原包。本次仅重新构建原生 DLL，并核对存档发布包；未用新版基底重新合成游戏资源，也未运行游戏。

完整历史安装包中的内容 ZIP、原装 RevenantFix、游戏资产、整合包和存档未上传到源码分支。原发布包 SHA-256 见 release-sha256.txt。
