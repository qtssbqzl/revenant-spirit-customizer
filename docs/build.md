# Build / 构建作者原生模块

Windows x64、MSVC、CMake 3.21+。在仓库根执行：

    cmake -S . -B build -A x64
    cmake --build build --config Release

CMake 通过固定提交引用 MinHook。已拥有该固定版本的本地 MinHook checkout 时，可附加 -DFETCHCONTENT_SOURCE_DIR_MINHOOK=<MinHook 本地目录> 避免再次下载。构建两个作者模块：build/Release/FamilySelectionBridge.dll 和 build/Release/RevenantFamilyVanillaSync.dll；仅启用 REVENANT_VANILLA_SYNC 目标。

native/generated/ComboVariants.inc 是原版预览构建用的 133 条内部映射，data/variants.json 为该发布阶段的对应数据；内部表项不等于菜单中去重后的 124 个可选项。需要改变数据时两处保持一致。ComboSummon.cpp 根据原工作区历史保留原版预览源代码，撤销 12 月 21/25 对后续整合包的两次专属地址分支变更；不宣称不同编译环境能产生字节完全一致的 12 月 13 日二进制。

完整试玩请先下载原 Release 并解压；把自编译两个 DLL 替换到包根 native/，勿替换第三方 RevenantFix.dll 或 Seamless Co-op 本体。profiles/ 的配置与脚本要放包根目录，ME3 和 mod 资源须按完整包的相对路径保留。此工程仅构建作者模块，并非所有游戏内容资产的生成工具；不把第三方预编译 DLL、游戏资源、存档、日志放进 Git。
本次整理已在 Windows x64 / MSVC 19.51 / Visual Studio 18 环境实际配置、编译通过；未启动或重新实测游戏内行为。原 Release 下载包保持原 SHA-256。
