# 复仇者骨灰自定义 · 基米包兼容版

这是 `kimi-compat` 独立维护分支。

当前快照：**1.41-jimibao**（原发布包内部版本名 1.3 · 基米包 2.8.2 Preview 8，2026-12-25）。

- 200 个可选骨灰头目变体，另可恢复原版家人；三个独立召唤槽。
- 拼音分组、原有选择编号保持不变。
- 适配 Preview 8 原装 RevenantFix 的家人齐聚清理入口。
- 原版 ME3 用户请使用 [main 分支](https://github.com/qtssbqzl/revenant-spirit-customizer/tree/main) 和 [原版 Release](https://github.com/qtssbqzl/revenant-spirit-customizer/releases/tag/vanilla-coop-preview)，本分支不适用于该安装方式。

## 使用

原发布包文件名为 `Revenant-Spirit-Customizer-1.41-jimibao.zip`。已持有此包的玩家：在基米包内停用旧内容 MOD 和旧 DLL，导入新内容 ZIP 与 `RevenantFamilyCombo.dll`，内容包放在基础整合包下方；联机各端应使用相同版本。详见 [安装说明](docs/install-zh-CN.txt)。

此分支记录作者源码、名单、内容生成脚本及原发布包校验和；不复制整个基米包、不将原始/整合游戏资源或第三方二进制直接纳入源码仓库。内容生成需要玩家自行准备合法获取的对应版本基底与工具。

## 目录

- `native/`：兼容 DLL 源码与 211 项内部映射（包括隐藏条目与重复变体）。
- `data/`：对应召唤名单。
- `tools/`：内容构建脚本和基表。
- `docs/`：构建、安装、召唤目录、校验和。
- `third-party/`：第三方依赖许可与声明。

[构建说明](docs/build.md) · [头目目录](docs/summon-catalog-zh-CN.txt) · [发布包校验和](docs/release-sha256.txt)

原发布时编译、参数和压缩包校验通过；游戏内召唤、家人齐聚和联机仍待实测。Preview 9 与后续版本不在此次发布的兼容性声明内。
