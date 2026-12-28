# Revenant Spirit Customizer — Vanilla & Co-op Preview
# 黑夜君临 · 复仇者家人自定义（原版 ME3）

在《艾尔登法环 黑夜君临》原版游戏中自定义复仇者的三个召唤位置：海伦、弗雷德里克、塞巴斯蒂安。中文菜单共 124 个可选召唤变体，支持拼音首字母分组、恢复原版家人，以及私房联机各玩家各自选择和显示。

**适用版本：Nightreign 1.03.3，ME3 0.10.1，Windows x64。** 此仓库维护原版 ME3 预览分支，不是基米包 1.3/1.4/1.41，也不支持官方匹配。请备份存档。

## 下载与安装

从 [Vanilla & Co-op Preview Release](https://github.com/qtssbqzl/revenant-spirit-customizer/releases/tag/vanilla-coop-preview) 下载完整 ZIP；main 是源码，不是可直接启动的游戏安装包。

1. 完整解压 ZIP，打开 Steam，退出运行中的游戏。
2. 离线双击 Launch-Revenant-Family.cmd（使用 RevenantSpiritsTest.sl2 存档）。
3. 私房联机须另装兼容的 [Seamless Co-op](https://www.nexusmods.com/eldenringnightreign/mods/3)，将自己的 nrsc.dll 和所需配置放在 native，队友用相同包，再运行 Launch-Revenant-Family-Coop.cmd（使用 RevenantSpiritsCoop.sl2 存档）。不进入官方匹配。
4. 圆桌进入角色选择 → 复仇者家人自定义，各自选择三个位置。如同伴数据在召唤发生时不可用，会回退到默认条目。

原发布为 Preview；作者后续反馈多人实测正常，但并非所有组合和更新版本皆已验证。ME3 文档：[me3.help](https://me3.help/)。

[原版预览召唤目录](docs/summon-catalog-zh-CN.txt) · [离线说明](docs/offline-install-zh-CN.txt) · [开发构建](docs/build.md) · [原包 SHA-256](docs/release-sha256.txt)

源码快照标签：vanilla-coop-preview-source（保留原有 Release 标签和 ZIP，不覆盖历史）。

## 工程目录

    native/          FamilySelectionBridge / VanillaSync 的作者 C++ 源码
    native/generated/ 原版预览映射表
    data/            原版候选/三槽映射数据
    profiles/        ME3 配置和启动脚本（用于完整发布包）
    docs/            构建、安装、召唤清单
    third-party/     第三方许可与来源说明
    CMakeLists.txt

只将本项目的可维护源文件放入仓库；完整修改后资源和预编译文件继续存在原 Release。MinHook、ME3 与 RevenantFix 是第三方项目，保留其许可；游戏及原资源权利归原权利人。作者源码未另行指定开源许可证，不代替第三方授权。

## English

A vanilla-game ME3 mod for Nightreign 1.03.3 with 124 Chinese-menu summon choices across three independent slots, pinyin grouping, offline use and private Seamless Co-op preview synchronization. Download the original release to play. This repository exposes the author-maintained code and vanilla data, without republishing entire game files or the modpack-specific newer edition.