# 作业2：树结构应用 —— 模拟抖音评论系统（C 语言）

这是一个用 C 语言实现的命令行评论系统，按照作业文档使用**多叉树（N-ary Tree）**组织评论与回复。整个系统是一个由多棵评论树组成的森林：每条主评论是一棵树的根，回复是它的子节点，回复还可以继续被回复。

## 功能

| 菜单 | 功能 | 说明 |
| --- | --- | --- |
| 1 | 添加主评论 | 输入评论内容与作者，自动分配唯一 ID |
| 2 | 添加回复 | 输入父评论 ID、回复内容与作者；回复可多层嵌套 |
| 3 | 显示所有评论 | 前序遍历，以缩进体现评论的层次结构 |
| 4 | 查找评论 | 子菜单：按 ID 查找，或按作者查找 |
| 5 | 删除评论 | 删除指定评论及其所有子评论（级联删除） |
| 6 | 点赞评论 | 给指定评论点赞，点赞数加一 |
| 7 | 统计信息 | 主评论数量、总评论数量、平均每主评论回复数 |
| 0 | 退出程序 | 释放所有动态内存后退出 |

限制与约定：

- `MAX_CONTENT_LEN = 512`：评论内容的最大字节数（含字符串结束符）。
- `MAX_AUTHOR_LEN = 64`：作者名称的最大字节数（含字符串结束符）。
- `MAX_DEPTH = 3`：最大嵌套深度。主评论深度为 0，回复的深度为父评论深度加 1；深度为 3 的评论不能再被回复。
- `INIT_CHILDREN_CAPACITY = 4`：主评论数组、子评论数组的初始容量，容量不足时按 2 倍扩容。
- 评论 ID 从 1 开始递增，删除评论后不复用；添加失败的评论不会占用 ID。
- 时间戳通过 `time(NULL)` 记录在节点中。

## 目录结构

```text
homework2-comment-system/
├── README.md
├── .gitignore
├── comments/
│   └── comment_system.c      # 完整程序：数据结构、核心功能、菜单、main
└── tests/
    ├── unit_tests.c          # 核心函数的单元测试
    └── run_tests.py          # 编译并运行单元测试与端到端测试
```

## 编译和运行

要求：支持 C11 的 GCC（或兼容的 C 编译器）。在 Windows 上可使用 Dev-C++ 自带的 MinGW GCC。

```powershell
cd comments
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 comment_system.c -o comment_system.exe
./comment_system.exe
```

Linux / macOS 下可以去掉字符集选项：

```bash
cd comments
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 comment_system.c -o comment_system
./comment_system
```

如果 Windows 终端不能正确显示中文，可以先执行 `chcp 65001` 切换到 UTF-8，或改用 `-fexec-charset=GBK` 编译。

## 使用示例

启动后显示主菜单，输入数字选择操作：

```text
========== 评论系统 ==========
1. 添加主评论
2. 添加回复
3. 显示所有评论
4. 查找评论
5. 删除评论
6. 点赞评论
7. 统计信息
0. 退出程序
================================
请选择操作：
```

一次典型操作：选择 `1` 添加主评论；选择 `2` 并输入父评论 ID 添加回复；选择 `3` 查看树形结构。`displayComment` 每层使用两个空格缩进，输出格式为：

```text
[作者] 评论内容 (点赞: 0, ID: 1)
  [作者] 我是回复 (点赞: 0, ID: 2)
    [作者] 我是回复的回复 (点赞: 0, ID: 3)
```

查找评论选择 `4` 后进入子菜单：

```text
========== 查找评论 ==========
1. 根据ID查找
2. 根据作者查找
0. 返回主菜单
================================
```

## 数据结构

```c
typedef struct CommentNode {
    int id;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];
    time_t timestamp;
    int likeCount;

    struct CommentNode *parent;      /* 父节点，主评论为 NULL */
    struct CommentNode **children;   /* 动态的子节点指针数组 */
    int childCount;
    int childCapacity;
    int depth;                       /* 主评论为 0 */
} CommentNode;

typedef struct {
    CommentNode **rootComments;      /* 主评论数组（森林） */
    int rootCount;
    int rootCapacity;
    int nextId;
} CommentSystem;
```

- 每个节点保存 `parent` 指针，方便从子节点找到父节点；主评论的 `parent` 为 `NULL`。
- `children` 是按需扩容的指针数组，因此一个评论可以有任意多个回复。
- `depth` 用于实现深度限制；`MAX_DEPTH = 3` 时最多可有四层节点（主评论 depth 0 到回复 depth 3）。

## 主要函数

| 模块 | 函数 |
| --- | --- |
| 节点/系统 | `createCommentNode`、`initCommentSystem`、`freeCommentSystem` |
| 添加 | `addRootComment`、`addReply` |
| 遍历 | `displayComment`（前序）、`postOrderTraverse`（后序）、`displayAllComments` |
| 查找 | `findCommentById`、`findCommentInSystem`、`findCommentsByAuthor` |
| 删除 | `removeFromParent`、`deleteComment`、`deleteCommentFromSystem` |
| 统计/辅助 | `countAllComments`、`countTotalComments`、`getTreeDepth`、`likeComment`、`inputCommentInfo` |
| 菜单 | `showMainMenu`、`showSearchMenu` |

主要操作的时间复杂度：添加主评论、给已有父评论添加回复为均摊 O(1)；查找为 O(n)；删除评论为 O(m)，其中 m 为被删除子树的节点数。

### 实现中的健壮性处理

在遵循文档给出的结构体和函数划分的基础上，对文档示例代码中的若干边界问题做了修正：

- 所有 `malloc` / `realloc` 都检查返回值；`realloc` 先保存到临时指针，失败时不丢失原数组。
- 添加回复时检查深度上限、重复挂接和成环；添加失败的节点由调用者立即释放，不泄漏内存，也不占用评论 ID。
- `removeFromParent` 会清空被移除节点的 `parent` 并修正整棵子树的深度，避免出现悬空的父指针。
- `deleteComment` 从最后一个子节点开始逐个释放，避免边删除边移动数组造成漏删；退出时释放森林、子节点数组和所有节点。
- 输入使用 `fgets` 加整数校验，非法菜单选项不会造成死循环；EOF 时也能正常释放资源退出。
- 按作者查找会收集所有匹配结果（每个匹配只显示一次），不会因为固定的 100 条上限而截断，也不会把匹配节点的整棵子树重复打印。

文档中标注为 ⭐ 的扩展功能（按点赞数/时间排序、保存与加载文件、可视化显示）不属于本次必做范围，未在菜单中实现。

## 测试

需要 Python 3 和 GCC。测试脚本会查找 `CC` 环境变量、`PATH` 中的 `gcc`，以及 Dev-C++ / MSYS2 的常见安装路径；也可以手动设置：

```powershell
$env:CC = 'D:\soft\Dev-Cpp\MinGW64\bin\gcc.exe'
python tests/run_tests.py
```

测试脚本会：

1. 使用 `-std=c11 -Wall -Wextra -Wpedantic -O2` 严格编译主程序和单元测试，出现警告即失败；
2. 运行 `tests/unit_tests.c`，覆盖节点创建、容量扩容、深度限制、环路拒绝、前序/后序遍历、按 ID/作者查找、点赞、摘除子树、级联删除、统计与边界情况；
3. 以真实的标准输入驱动编译后的程序，走完整个菜单流程，验证树形显示、查找输出、深度拒绝、点赞、删除、统计以及退出；
4. 验证空输入（EOF）时程序也能正常退出。

最近一次运行结果：

```text
[1/3] 编译通过（严格警告选项下无警告）
[2/3] 单元测试通过（196 项检查）
[3/3] 端到端交互测试通过
[附加] 空输入 / EOF 退出测试通过

全部测试通过。
```

##  Git 提交

```bash
git add .
git commit -m "feat: implement comment system with N-ary tree"
git branch -M main
git remote add origin <仓库地址>
git push -u origin main
```
