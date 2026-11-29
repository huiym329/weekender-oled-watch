# 发布到GitHub：从文件夹到项目主页

## 可直接复制的文稿

仓库名：`weekender-oled-watch`

英文简介（Description）：

> A DIY XIAO ESP32-C3 OLED watch with network time sync, rotating watch faces, daily progress and a weekend countdown.

中文简介：

> 基于XIAO ESP32-C3与OLED的手表原型，支持网络校时、五页自动轮播、今日进度与周末倒计时。

发布配文：

> 做了一块有点“盼周末”属性的OLED手表。
>
> 它能显示真实时间、日期和星期，也能画一个会走动的指针表盘。我还加了两页：今天已过去百分之多少，以及距离周末还有几天，各配一条进度条和一句随时间变化的短句。
>
> 上午是“新的一天，开个好头”，周五是“周五已到，快乐预热”。比起只报时，我更想让这个小屏幕有一点陪伴感。
>
> 主控是XIAO ESP32-C3，显示部分用OLED，结构部分结合已有表壳和表带。目前采用USB供电，五页自动轮播，不需要新增按键或传感器。项目里整理了代码、接线、结构文件和制作过程，后面继续完善前盖与装配。
>
> 项目地址：发布后在这里粘贴仓库链接。

Topic标签建议：`esp32`、`esp32-c3`、`xiao`、`oled`、`arduino`、`diy`、`wearable`。
在确认实物驱动前不添加SSD1306作为硬件型号标签。

## 第一步：认识要上传的文件夹

解压发布包，进入`weekender-oled-watch`，根目录应直接看到README.md、firmware、hardware、assets、docs。
把它理解为装项目资料的文件夹：README是门面，firmware是代码，hardware是结构，assets是照片，docs是教程。
不是把Arduino“部署成网站”，也不是让GitHub代替开发板运行程序。

## 第二步：加入成品照片

按`PHOTOS.md`命名，把照片复制进`assets/images`。
已有assembly.jpg仅为制作过程照片。没有成品照片时保留它，不要当成完成装配展示。
主图准备好后，在README里加入：

```markdown
![手表成品](assets/images/hero.jpg)
```

照片要能看清OLED，避免反光。视频可录完整46秒轮播。

## 第三步：新建仓库

1. 登录自己的GitHub账号，打开 https://github.com/new 。
2. Owner选自己的账号。
3. Repository name填`weekender-oled-watch`。
4. Description复制上方英文或中文简介。
5. 想公开展示就选Public；希望先自己预览就选Private，整理好后再决定公开。
6. 本发布包已有README与.gitignore，创建时不额外生成这两项。
7. 许可证按你的实际分享意愿与材料来源选择；本包没有替你指定统一许可证。
8. 点击Create repository。

## 第四步：上传文件

1. 空仓库页面点击`uploading an existing file`；如果已有文件，用`Add file → Upload files`。
2. 从电脑拖入`weekender-oled-watch`里面的文件与子文件夹，保留内部层级。
3. 不要只上传ZIP；否则首页不会自动展开代码和文稿。
4. 不要把外层weekender-oled-watch文件夹也套在仓库根目录。根目录应直接有README.md。
5. 上传列表中检查`README.md`、`firmware/OLED_Clock/OLED_Clock.ino`、`assets/images/assembly.jpg`等路径。
6. 确认列表里没有真实`wifi_config.h`。网页手动上传时不能依赖.gitignore阻止你选中它。
7. Commit message填：`Add OLED watch firmware, documentation and hardware files`。
8. 新空仓库首次上传按界面提交。如果选择新分支，则继续点Compare & pull request、Create pull request，核对后Merge pull request，让文件进入默认分支。

网页上传单文件上限25 MiB，同批最多100个文件。本包体积很小，可以直接网页上传。
如果没有传上.gitignore，用Add file→Create new file，文件名填`.gitignore`，粘贴本包对应内容并提交。

## 第五步：检查主页

| 检查项 | 正常结果 |
| --- | --- |
| README位置 | 根目录直接显示项目说明 |
| 图片 | 能看到制作照片，不是破图 |
| 程序 | firmware目录下能直接查看ino源码 |
| 网络配置 | 只有example文件，没有真实密码 |
| CAD | hardware/cad下可下载STEP文件；不要求GitHub在线预览 |
| 链接 | SETUP、ARCHITECTURE等文档都能打开 |

## 第六步：完善右侧About

点About附近的编辑按钮，填写Description与Topics。
Website可以留空；目前没有必要为这个项目创建独立网站。
如希望让别人更容易看到，可在个人主页选择Customize your pins并固定此仓库。

## 第七步：后续更新

小改动可直接在网页打开文件，点击编辑图标，修改后Commit changes。
多文件更新可继续使用Upload files，保持路径一致。
不要为了更新而删除仓库重建，提交记录就是制作过程。
版本稳定后，可从Releases创建版本，例如`v0.1.0`；Tags是版本标记，Release是附带说明的版本发布页。
Release说明应写已实现功能与仍在验证的范围，不必现在就提供含个人网络信息的预编译固件。

## 不要上传哪些东西

只从这份发布文件夹上传，不要直接拖整个原始制作目录。
原始ino中可能有真实热点信息；旧bin也可能嵌入密码。编译目录、临时日志与历史包不必上传。
`.gitignore`只管理Git忽略规则，不会自动清除已经写进源码或历史记录的密码。

## 官方操作参考

- https://docs.github.com/en/get-started/start-your-journey/creating-a-repository-for-your-project-on-github
- https://docs.github.com/en/repositories/working-with-files/managing-files/adding-a-file-to-a-repository
