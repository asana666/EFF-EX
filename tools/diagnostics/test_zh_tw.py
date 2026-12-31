"""EFF-EX: check src/eiem_zh_tw.h (Traditional Chinese) against the Simplified text in src.

Run after every upstream merge. A missing entry is harmless in game (the text shows in Simplified),
a different printf field is not, so everything found here fails the check.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TABLE = ROOT / "src" / "eiem_zh_tw.h"
HAN = re.compile(r"[\u3400-\u9fff]")
TOKEN = re.compile(
    r'//[^\n]*|/\*.*?\*/|(?:u8|u|U|L)?R"(?P<d>[^(\s]*)\(.*?\)(?P=d)"'
    r'|(?P<prefix>u8|u|U|L)?"(?P<text>(?:[^"\\\n]|\\.)*)"'
    r"|'(?:[^'\\\n]|\\.)*'|\s+|.", re.S)
FIELD = re.compile(r"%(?:%|[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z|j|t|L)?[a-zA-Z])")
# Language names stay in their own language.
OWN_NAME = {"简体中文", "繁體中文", "简###lang", "繁###lang"}
# Sample text inside an English string.
ENGLISH = {"Preview: Endfield EFF layout & font scaling 123.45 / 预览文字"}
# Characters that only exist in Simplified and appear in the panel text.
SIMPLIFIED = set(
    "万与两个丰临为丽义仅从优会体侧关内写冯冲冻减凑几凭击则创别剑剧动势区单卫却压参双发变叠号听启员响图圆场"
    "块声处备头夺娇实宽对导将尔层属带帧庄应废开异张弹强归当录彻径忆态总惊惯戏扩扫扰抢报拟拢拦择挂挡换据摆摇敌敛数断"
    "无时昼显晒暂术机权杆条来极构标栏树样桥检横汇汤没洁浅测浏浓涡润湿滞满滤点烬热爱状独环现电画畅盖盘础确礼离积称稳"
    "筛简类紧红约级纯纵纹线组细终绑结绕绘绝统继绪续维综绿缓编缝缩缪网翘肤脚脸节荐莱获莹萤蓝装见观规视览觉触计订认让"
    "议记讶许设诀证识诊试询该语误说请诺读调负败质贴资赛跃轨转软轴轻载辑输边达过运还进远连适选逻针钉钟钩铜铳银铺销锁"
    "错键镜长闪闭问间阈队阴阶际陈随隐静页顶项顺顿预颈频题颜额颤风饰饱驱驻验骏鸦麦黄齐并涂恒筑复于余后里")
MAINLAND = ("默認", "設置", "內存", "顯存", "鼠標", "音頻", "文件", "屏幕", "窗口", "界面", "加載", "激活",
            "當前", "全局", "實時", "重置", "異步", "剪貼板", "分辨率", "性能", "插入式", "緩存", "支持")


def literals(path):
    """(line, prefix, text) of every string literal; adjacent literals are joined like the compiler does."""
    source = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    found, current = [], None
    for match in TOKEN.finditer(source):
        text = match.group(0)
        if match.group("text") is not None:
            if current:
                current[2] += match.group("text")
            else:
                current = [source.count("\n", 0, match.start()) + 1, match.group("prefix") or "", match.group("text")]
        elif text.isspace() or text.startswith(("//", "/*")):
            continue
        elif current:
            found.append(tuple(current))
            current = None
    return source, found


def shape(text):
    """Everything a translation must keep: printf fields in order, line breaks, outer spaces, ImGui ID."""
    label, mark, ident = text.partition("##")
    return (FIELD.findall(label), text.count("\\n"), len(label) - len(label.lstrip(" ")),
            len(label) - len(label.rstrip(" ")), mark + ident)


def main():
    problems = []
    _, entries = literals(TABLE)
    strings = [text for _, _, text in entries if text != "grow the Traditional Chinese index"]
    strings = [text for text in strings if not text.startswith("eiem_")]
    if len(strings) % 2:
        sys.exit("FAIL table does not consist of pairs")
    table = {}
    for zh, tw in zip(strings[::2], strings[1::2]):
        if zh in table:
            problems.append(f"duplicate entry: {zh}")
        table[zh] = tw
        if shape(zh) != shape(tw):
            problems.append(f"printf field, line break, outer space or ID differs: {zh}\n    {tw}")
        label = tw.partition("##")[0]
        if left := sorted(set(label) & SIMPLIFIED):
            problems.append(f"Simplified characters {''.join(left)} left in: {tw}")
        if words := [word for word in MAINLAND if word in label]:
            problems.append(f"Mainland wording {' '.join(words)} in: {tw}")

    used = set()
    for path in sorted([*(ROOT / "src").glob("*.h"), *(ROOT / "src").glob("*.cpp")]):
        if path == TABLE:
            continue
        source, found = literals(path)
        for line, prefix, text in found:
            if not HAN.search(text) or prefix == "L" or text in OWN_NAME or text in ENGLISH:
                continue
            used.add(text)
            if text not in table:
                problems.append(f"not translated: src/{path.name}:{line}: {text}")
        # The two-language form skips the table; it must go through EiemZhTw::Text or Localized.
        for match in re.finditer(r'english\s*\?\s*"(?:[^"\\\n]|\\.)*"\s*:\s*u8"((?:[^"\\\n]|\\.)*)"', source):
            if HAN.search(match.group(1)) and match.group(1) not in OWN_NAME:
                line = source.count("\n", 0, match.start()) + 1
                problems.append(f"bypasses the table: src/{path.name}:{line}: {match.group(1)}")
    problems += [f"no longer used: {zh}" for zh in table if zh not in used]

    for problem in problems:
        print("FAIL", problem)
    if problems:
        print(f"{len(problems)} problem(s), {len(table)} entries")
        return 1
    print(f"PASS Traditional Chinese table: {len(table)} entries, all text covered, fields and IDs identical")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
