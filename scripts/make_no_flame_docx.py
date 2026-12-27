from pathlib import Path
import re

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH


ROOT = Path(__file__).resolve().parent
SRC = ROOT / "安居哨兵_作品说明书_填写版.docx"
OUT = ROOT / "安居哨兵_作品说明书_去火焰版.docx"


def delete_paragraph(paragraph):
    element = paragraph._element
    parent = element.getparent()
    if parent is not None:
        parent.remove(element)


def delete_row(row):
    tr = row._tr
    parent = tr.getparent()
    if parent is not None:
        parent.remove(tr)


def replace_text(text: str) -> str:
    replacements = [
        ("火焰/烟雾风险", "烟雾风险"),
        ("声音、火焰、烟雾和 DHT11", "声音、烟雾和 DHT11"),
        ("声音、火焰、烟雾等", "声音、烟雾等"),
        ("声音、火焰、烟雾模块", "声音、烟雾模块"),
        ("声音、火焰、烟雾检测", "声音、烟雾检测"),
        ("声音、火焰、烟雾轮询周期", "声音、烟雾轮询周期"),
        ("声音、火焰和烟雾", "声音和烟雾"),
        ("声音、火焰、烟雾", "声音、烟雾"),
        ("异常声音、火焰、烟雾或温度过高", "异常声音、烟雾或温度过高"),
        ("异常声音、火焰、烟雾和语音求助", "异常声音、烟雾和语音求助"),
        ("异常声响、火焰、烟雾、温度变化", "异常声响、烟雾、温度变化"),
        ("异常声响、火焰、烟雾", "异常声响、烟雾"),
        ("火焰、烟雾风险", "烟雾风险"),
        ("火焰、烟雾", "烟雾"),
        ("火焰和烟雾", "烟雾"),
        ("声音/火焰/烟雾/DHT11", "声音/烟雾/DHT11"),
        ("声音/火焰/烟雾", "声音/烟雾"),
        ("火焰传感器、", ""),
        ("、火焰传感器", ""),
        ("火焰传感器", ""),
        ("火焰 DO 触发后进入报警状态，并可上报 `flame_detected`", ""),
        ("火焰/烟雾报警冷却时间", "烟雾报警冷却时间"),
        ("火焰/烟雾 3 s", "烟雾 3 s"),
        ("火焰/烟雾报警", "烟雾报警"),
        ("火焰 P8_7、", ""),
        ("、火焰 P8_7", ""),
        ("火焰 P8_7", ""),
        ("、火焰 P8_7、", "、"),
        ("三路数字传感器输入", "两路数字传感器输入"),
        ("事件码共 11 类", "事件码共 10 类"),
    ]
    for old, new in replacements:
        text = text.replace(old, new)
    text = re.sub(r"声音\s*P3_1、\s*烟雾\s*P15_4\s*三路", "声音 P3_1、烟雾 P15_4 两路", text)
    text = text.replace("Sentinel 核心检测与报警部分使用 9 路 GPIO", "Sentinel 核心检测与报警部分使用 8 路 GPIO")
    text = text.replace("声音 P3_1、烟雾 P15_4 三路数字传感器输入", "声音 P3_1、烟雾 P15_4 两路数字传感器输入")
    text = text.replace("声音 P3_1、烟雾 P15_4，两路", "声音 P3_1、烟雾 P15_4 两路")
    text = text.replace("（声音 1 s、火焰/烟雾 3 s）", "（声音 1 s、烟雾 3 s）")
    text = text.replace("（声音 1 s、烟雾 3 s）", "（声音 1 s、烟雾 3 s）")
    text = re.sub(r"、{2,}", "、", text)
    text = text.replace("，、", "，")
    text = text.replace("、，", "，")
    text = text.replace("：，", "：")
    return text


doc = Document(SRC)

paragraphs_to_delete = []
for paragraph in doc.paragraphs:
    text = paragraph.text
    if "KY-026" in text or "Flame Sensor" in text or "flame_detected" in text:
        paragraphs_to_delete.append(paragraph)
    else:
        new_text = replace_text(text)
        if new_text != text:
            paragraph.text = new_text

for paragraph in paragraphs_to_delete:
    delete_paragraph(paragraph)

for table in doc.tables:
    rows_to_delete = []
    for row in table.rows:
        row_text = " ".join(cell.text for cell in row.cells)
        if (
            "火焰传感器" in row_text
            or "flame_detected" in row_text
            or "火焰报警" in row_text
            or "KY-026" in row_text
        ):
            rows_to_delete.append(row)
            continue
        for cell in row.cells:
            text = cell.text
            new_text = replace_text(text)
            if new_text != text:
                cell.text = new_text
    for row in rows_to_delete:
        delete_row(row)

# Renumber smoke event after removing flame event code.
for table in doc.tables:
    for row in table.rows:
        cells = [cell.text.strip() for cell in row.cells]
        if len(cells) >= 4 and cells[1] == "smoke_detected":
            row.cells[0].text = "10"

# Renumber references and keep them left aligned to avoid stretched English lines.
in_refs = False
ref_index = 1
for paragraph in doc.paragraphs:
    text = paragraph.text.strip()
    if text == "第五部分 参考文献" or text == "参考文献":
        in_refs = True
        ref_index = 1
        continue
    if not in_refs or not text:
        continue
    if re.match(r"^\[\d+\]\s*", text):
        paragraph.text = re.sub(r"^\[\d+\]\s*", f"[{ref_index}] ", text)
        ref_index += 1
        paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT

doc.save(OUT)
print(OUT)
