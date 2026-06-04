# RBTray 待实现功能
## 添加更多语言

# 已完成
## 1. 唤起被最小化的程序 + 快捷键 ✅

- [x] **Ctrl+Alt+Up** 恢复最近最小化的窗口（LIFO 顺序）
- [x] 内部维护 `_hwndStack[]` 跟踪最小化顺序
- [x] 窗口恢复时从栈中移除，新最小化时入栈

## 2. 托盘菜单增强 ✅

- [x] **全局 RBTray 托盘图标**（与最小化窗口图标共存）
  - 图标使用现有 IDI_RBTRAY 资源
  - uID = GLOBAL_TRAY_ID (0xFFFF)
- [x] **全局右键菜单**（全局图标 + 每个窗口图标均包含）：
  - 设置 — 弹设置对话框
  - 暂停/恢复 — 切换 gPaused 状态
  - 退出 — 恢复所有窗口后退出
- [x] **设置对话框** (IDD_SETTINGS)：显示版本号、当前暂停状态
- [x] **暂停功能** (gPaused)：
  - 暂停时忽略右键最小化（MouseProc 和 MinimizeWindowToTray 均检查）
  - 暂停时托盘提示改为 "RBTray (Paused)"
  - 菜单项文字动态切换 "暂停"/"恢复"

## 3. 退出时唤醒所有被最小化的程序 ✅

- [x] `WM_CLOSE` 分支显式恢复所有窗口后再销毁
- [x] `--exit` 路径走 `WM_CLOSE` → `WM_DESTROY` 流程
- [x] 系统托盘全局图标在退出前删除
