# GitHub 同步约定

## 远程仓库

- 地址：https://github.com/tomhangs1989/Qt_Project.git
- 远程名：`origin`，分支：`main`

## 提交流程

每次代码修改后自动执行：

```bash
git add -A
git commit -m "智能宠物喂养监测系统<版本>" -m "<具体改动说明>"
git push origin main
```

## 提交信息格式

- **标题**：`智能宠物喂养监测系统` + 版本号（当前 v2，以 VERSION 文件为准）
- **正文**：具体改动说明，沿用约定式前缀（feat / fix / docs / style / test / chore / revert）

## 版本管理

- 版本号记录在仓库根目录 `VERSION` 文件中（当前 `v2`）
- 版本升级时先更新 `VERSION` 文件，之后的提交标题使用新版本号
