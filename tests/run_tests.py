#!/usr/bin/env python3
"""编译评论系统并运行单元测试与端到端交互测试。

用法：
    python tests/run_tests.py

如果 gcc 不在 PATH 中，可以用环境变量 CC 指定 gcc 可执行文件的路径。
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "comments" / "comment_system.c"
UNIT_SOURCE = ROOT / "tests" / "unit_tests.c"
BUILD_DIR = ROOT / "tests" / "_build"
EXE = BUILD_DIR / "comment_system_test.exe"
UNIT_EXE = BUILD_DIR / "unit_tests.exe"


def find_gcc() -> str:
    candidates = [
        os.environ.get("CC"),
        shutil.which("gcc"),
        r"D:\soft\Dev-Cpp\MinGW64\bin\gcc.exe",
        r"C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\gcc.exe",
        r"C:\Program Files\Dev-Cpp\MinGW64\bin\gcc.exe",
        r"C:\msys64\ucrt64\bin\gcc.exe",
        r"C:\msys64\mingw64\bin\gcc.exe",
        r"C:\TDM-GCC-64\bin\gcc.exe",
    ]
    for candidate in candidates:
        if candidate and Path(candidate).exists():
            return candidate
    raise SystemExit("未找到 gcc，请把 CC 环境变量设置为 gcc 可执行文件的路径。")


def compile_programs(gcc: str) -> None:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    common_flags = [
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-O2",
        "-finput-charset=UTF-8",
        "-fexec-charset=UTF-8",
    ]
    targets = [
        (SOURCE, EXE),
        (UNIT_SOURCE, UNIT_EXE),
    ]
    for source, output in targets:
        result = subprocess.run(
            [gcc, *common_flags, str(source), "-o", str(output)],
            capture_output=True,
            timeout=120,
        )
        if result.returncode != 0:
            sys.stderr.buffer.write(result.stderr)
            raise SystemExit(f"编译失败：{source.name}")
        if result.stderr.strip():
            sys.stderr.buffer.write(result.stderr)
            raise SystemExit(f"编译时出现警告：{source.name}")
    print("[1/3] 编译通过（严格警告选项下无警告）")


def run_unit_tests() -> int:
    result = subprocess.run([str(UNIT_EXE)], capture_output=True, timeout=60)
    stdout = result.stdout.decode("utf-8", "replace")
    if result.returncode != 0 or "All unit tests passed." not in stdout:
        sys.stderr.write(stdout[-5000:])
        sys.stderr.buffer.write(result.stderr)
        raise SystemExit("单元测试失败")
    match = re.search(r"Unit test checks: (\d+), failures: 0", stdout)
    if not match:
        sys.stderr.write(stdout[-2000:])
        raise SystemExit("未找到单元测试统计信息")
    checks = int(match.group(1))
    print(f"[2/3] 单元测试通过（{checks} 项检查）")
    return checks


def build_script() -> list[str]:
    """一次完整的交互流程，覆盖菜单的每个分支和边界情况。"""
    script: list[str] = ["abc"]                          # 主菜单输入非数字
    script += ["1", "这个视频太棒了！", "小明"]              # 主评论 ID 1
    script += ["1", "学到了", "小红"]                       # 主评论 ID 2
    script += ["2", "1", "我也觉得！", "小刚"]               # 回复 ID 3（深度 1）
    script += ["2", "3", "+1", "小明"]                      # 回复 ID 4（深度 2）
    script += ["2", "4", "确实", "小丽"]                    # 回复 ID 5（深度 3）
    script += ["2", "5", "第4层应该失败", "测试员"]          # 超过深度限制，应失败
    script += ["2", "1", "补充回复", "小刚"]                # 回复 ID 6
    script += ["3"]                                          # 显示所有评论（第一次）
    script += ["4"]                                          # 进入查找子菜单
    script += ["1", "4"]                                     # 根据 ID 查找
    script += ["1", "999"]                                   # 查找不存在的 ID
    script += ["2", "小明"]                                  # 根据作者查找（多个结果）
    script += ["2", "没有这个人"]                            # 查找不存在的作者
    script += ["9"]                                          # 非法子菜单选项
    script += ["0"]                                          # 返回主菜单
    script += ["6", "1"]                                     # 点赞评论 1（第 1 次）
    script += ["6", "1"]                                     # 点赞评论 1（第 2 次）
    script += ["4", "1", "1", "0"]                           # 查找评论 1，应显示最新点赞数
    script += ["5", "3"]                                     # 级联删除评论 3 及其子树
    script += ["3"]                                          # 显示所有评论（第二次）
    script += ["7"]                                          # 第一次统计
    script += ["5", "2"]                                     # 删除主评论 2
    script += ["5", "999"]                                   # 删除不存在的评论
    script += ["7"]                                          # 第二次统计
    script += ["0"]                                          # 退出
    return script


FIRST_DISPLAY = """--- 主评论 1 ---
[小明] 这个视频太棒了！ (点赞: 0, ID: 1)
  [小刚] 我也觉得！ (点赞: 0, ID: 3)
    [小明] +1 (点赞: 0, ID: 4)
      [小丽] 确实 (点赞: 0, ID: 5)
  [小刚] 补充回复 (点赞: 0, ID: 6)

--- 主评论 2 ---
[小红] 学到了 (点赞: 0, ID: 2)"""

SECOND_DISPLAY = """--- 主评论 1 ---
[小明] 这个视频太棒了！ (点赞: 2, ID: 1)
  [小刚] 补充回复 (点赞: 0, ID: 6)

--- 主评论 2 ---
[小红] 学到了 (点赞: 0, ID: 2)"""


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def extract_display_blocks(out: str) -> list[str]:
    pattern = re.compile(
        r"========== 评论列表 ==========\n(.*?)\n==============================\n",
        re.DOTALL,
    )
    return [block.strip() for block in pattern.findall(out)]


def run_end_to_end() -> None:
    script = build_script()
    payload = ("\n".join(script) + "\n").encode("utf-8")
    result = subprocess.run(
        [str(EXE)], input=payload, capture_output=True, timeout=60
    )
    require(result.returncode == 0, f"程序退出码不是 0：{result.returncode}")
    require(result.stderr == b"", "程序向 stderr 输出了内容")
    out = result.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
    require(out.startswith("欢迎使用评论系统！"), "缺少欢迎语")
    require("感谢使用，再见！" in out[-120:], "缺少退出提示")

    # 主菜单、子菜单和无效输入处理
    for item in [
        "1. 添加主评论",
        "2. 添加回复",
        "3. 显示所有评论",
        "4. 查找评论",
        "5. 删除评论",
        "6. 点赞评论",
        "7. 统计信息",
        "0. 退出程序",
        "1. 根据ID查找",
        "2. 根据作者查找",
        "0. 返回主菜单",
    ]:
        require(item in out, f"菜单中缺少选项：{item}")
    require(
        out.count("无效的选择，请重新输入！") == 2,
        "非法的主菜单选项和子菜单选项应各提示一次",
    )

    # 添加主评论、回复，以及深度限制
    require(out.count("主评论添加成功！") == 2, "应添加两条主评论")
    require(out.count("回复添加成功！") == 4, "应成功添加四条回复")
    require(out.count("超过最大嵌套深度（3层）！无法添加回复。") == 1,
            "第四次嵌套回复应被拒绝")
    require("ID: 7" not in out, "失败的回复不应消耗评论 ID")

    # 两次显示所有评论的完整树形结果（同时验证缩进、顺序、级联删除、点赞数）
    displays = extract_display_blocks(out)
    require(len(displays) == 2, "应出现两次评论列表输出")
    require(displays[0] == FIRST_DISPLAY, "第一次显示评论的树形结构不正确")
    require(displays[1] == SECOND_DISPLAY, "删除后的评论列表不正确")

    # 按 ID 查找与按作者查找
    require(out.count("找到评论：") == 2, "应成功按 ID 找到两次")
    search_parts = out.split("找到评论：\n")
    require(len(search_parts) == 3, "按 ID 查找输出结构异常")
    expected_first_search = (
        "[小明] +1 (点赞: 0, ID: 4)\n"
        "  [小丽] 确实 (点赞: 0, ID: 5)\n"
    )
    require(search_parts[1].startswith(expected_first_search),
            "按 ID 查找评论 4 应显示其子树")
    expected_second_search = (
        "[小明] 这个视频太棒了！ (点赞: 2, ID: 1)\n"
        "  [小刚] 我也觉得！ (点赞: 0, ID: 3)\n"
        "    [小明] +1 (点赞: 0, ID: 4)\n"
        "      [小丽] 确实 (点赞: 0, ID: 5)\n"
        "  [小刚] 补充回复 (点赞: 0, ID: 6)\n"
    )
    require(search_parts[2].startswith(expected_second_search),
            "按 ID 查找评论 1 应显示最新点赞数与完整子树")

    require(
        "小明 的所有评论：\n"
        "[小明] 这个视频太棒了！ (点赞: 0, ID: 1)\n"
        "    [小明] +1 (点赞: 0, ID: 4)\n" in out,
        "按作者查找结果不正确",
    )
    require("没有这个人 的所有评论：\n未找到作者为 没有这个人 的评论！" in out,
            "不存在的作者应提示未找到")
    require(out.count("未找到ID为 999 的评论！") == 2,
            "查找和删除不存在的 ID 应各提示一次")

    # 点赞
    require("评论 1 点赞成功！当前点赞数：1" in out, "第一次点赞提示不正确")
    require("评论 1 点赞成功！当前点赞数：2" in out, "第二次点赞提示不正确")

    # 删除
    require("评论 3 及其所有回复已删除！" in out, "删除评论 3 提示不正确")
    require("评论 2 及其所有回复已删除！" in out, "删除评论 2 提示不正确")

    # 统计信息
    stat_pattern = re.compile(
        r"========== 统计信息 ==========\n(.*?)\n==============================\n",
        re.DOTALL,
    )
    stats = [block.strip() for block in stat_pattern.findall(out)]
    require(len(stats) == 2, "应出现两次统计信息")
    require(
        stats[0]
        == "主评论数量：2\n总评论数量：3\n平均每主评论回复数：0.50",
        "第一次统计信息不正确",
    )
    require(
        stats[1]
        == "主评论数量：1\n总评论数量：2\n平均每主评论回复数：1.00",
        "第二次统计信息不正确",
    )

    print("[3/3] 端到端交互测试通过")


def run_empty_input_test() -> None:
    """EOF 时应正常释放资源并退出，而不是死循环。"""
    result = subprocess.run([str(EXE)], input=b"", capture_output=True, timeout=15)
    require(result.returncode == 0, "空输入（EOF）时退出码不是 0")
    out = result.stdout.decode("utf-8", "replace")
    require("欢迎使用评论系统！" in out, "空输入时未输出欢迎语")
    print("[附加] 空输入 / EOF 退出测试通过")


def main() -> int:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")

    gcc = find_gcc()
    print(f"使用编译器：{gcc}")
    compile_programs(gcc)
    run_unit_tests()
    run_end_to_end()
    run_empty_input_test()
    print("\n全部测试通过。")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as exc:
        print(f"\n测试失败：{exc}", file=sys.stderr)
        raise SystemExit(1)
