from __future__ import annotations

import re
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_CELL_VERTICAL_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Inches, Pt, RGBColor


ROOT = Path(__file__).resolve().parent
MD_PATH = ROOT / "83f0cc35578f4ce492d72d2b80a62d88_填写内容草稿.md"
OUT_PATH = ROOT / "安居哨兵_作品说明书_填写版.docx"


ACCENT = RGBColor(46, 116, 181)
DARK_ACCENT = RGBColor(31, 77, 120)
BODY = RGBColor(31, 41, 55)
MUTED = RGBColor(100, 116, 139)
TABLE_HEADER_FILL = "F2F4F7"
NOTE_FILL = "F8FAFC"


def set_run_font(run, size=None, bold=None, color=None, name="Microsoft YaHei"):
    run.font.name = name
    run._element.rPr.rFonts.set(qn("w:eastAsia"), name)
    run._element.rPr.rFonts.set(qn("w:ascii"), "Calibri")
    run._element.rPr.rFonts.set(qn("w:hAnsi"), "Calibri")
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color is not None:
        run.font.color.rgb = color


def set_paragraph_font(paragraph, size=10.5, color=BODY, bold=False):
    for run in paragraph.runs:
        set_run_font(run, size=size, color=color, bold=bold)


def set_cell_shading(cell, fill):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = tc_pr.find(qn("w:shd"))
    if shd is None:
        shd = OxmlElement("w:shd")
        tc_pr.append(shd)
    shd.set(qn("w:fill"), fill)


def prevent_row_split(row):
    tr_pr = row._tr.get_or_add_trPr()
    cant_split = tr_pr.find(qn("w:cantSplit"))
    if cant_split is None:
        cant_split = OxmlElement("w:cantSplit")
        tr_pr.append(cant_split)


def set_cell_margins(cell, top=80, start=120, bottom=80, end=120):
    tc = cell._tc
    tc_pr = tc.get_or_add_tcPr()
    tc_mar = tc_pr.first_child_found_in("w:tcMar")
    if tc_mar is None:
        tc_mar = OxmlElement("w:tcMar")
        tc_pr.append(tc_mar)
    for margin, value in (("top", top), ("start", start), ("bottom", bottom), ("end", end)):
        node = tc_mar.find(qn(f"w:{margin}"))
        if node is None:
            node = OxmlElement(f"w:{margin}")
            tc_mar.append(node)
        node.set(qn("w:w"), str(value))
        node.set(qn("w:type"), "dxa")


def set_table_width(table, widths_cm):
    table.autofit = False
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    for row in table.rows:
        for idx, cell in enumerate(row.cells):
            if idx < len(widths_cm):
                cell.width = Cm(widths_cm[idx])
                tc_pr = cell._tc.get_or_add_tcPr()
                tc_w = tc_pr.find(qn("w:tcW"))
                if tc_w is None:
                    tc_w = OxmlElement("w:tcW")
                    tc_pr.append(tc_w)
                tc_w.set(qn("w:w"), str(int(widths_cm[idx] / 2.54 * 1440)))
                tc_w.set(qn("w:type"), "dxa")


def patch_table_borders(table):
    tbl_pr = table._tbl.tblPr
    borders = tbl_pr.first_child_found_in("w:tblBorders")
    if borders is None:
        borders = OxmlElement("w:tblBorders")
        tbl_pr.append(borders)
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        node = borders.find(qn(f"w:{edge}"))
        if node is None:
            node = OxmlElement(f"w:{edge}")
            borders.append(node)
        node.set(qn("w:val"), "single")
        node.set(qn("w:sz"), "4")
        node.set(qn("w:space"), "0")
        node.set(qn("w:color"), "D0D7DE")


def format_inline_code(paragraph, text):
    parts = re.split(r"(`[^`]+`)", text)
    for part in parts:
        if not part:
            continue
        if part.startswith("`") and part.endswith("`"):
            run = paragraph.add_run(part[1:-1])
            set_run_font(run, size=9.5, color=RGBColor(64, 64, 64), name="Consolas")
            run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
        else:
            run = paragraph.add_run(part)
            set_run_font(run, size=10.5, color=BODY)


def setup_document(doc: Document):
    section = doc.sections[0]
    section.start_type = WD_SECTION.NEW_PAGE
    section.page_width = Cm(21)
    section.page_height = Cm(29.7)
    section.top_margin = Cm(2.2)
    section.bottom_margin = Cm(2.2)
    section.left_margin = Cm(2.3)
    section.right_margin = Cm(2.3)
    section.header_distance = Cm(1.2)
    section.footer_distance = Cm(1.2)

    styles = doc.styles
    normal = styles["Normal"]
    normal.font.name = "Microsoft YaHei"
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
    normal._element.rPr.rFonts.set(qn("w:ascii"), "Calibri")
    normal._element.rPr.rFonts.set(qn("w:hAnsi"), "Calibri")
    normal.font.size = Pt(10.5)
    normal.font.color.rgb = BODY
    normal.paragraph_format.space_after = Pt(6)
    normal.paragraph_format.line_spacing = 1.15

    for name, size, color, before, after in [
        ("Heading 1", 16, ACCENT, 16, 8),
        ("Heading 2", 13, ACCENT, 12, 6),
        ("Heading 3", 12, DARK_ACCENT, 8, 4),
    ]:
        style = styles[name]
        style.font.name = "Microsoft YaHei"
        style._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
        style._element.rPr.rFonts.set(qn("w:ascii"), "Calibri")
        style._element.rPr.rFonts.set(qn("w:hAnsi"), "Calibri")
        style.font.size = Pt(size)
        style.font.bold = True
        style.font.color.rgb = color
        style.paragraph_format.space_before = Pt(before)
        style.paragraph_format.space_after = Pt(after)
        style.paragraph_format.line_spacing = 1.15

    for name in ["List Bullet", "List Number"]:
        style = styles[name]
        style.font.name = "Microsoft YaHei"
        style._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
        style.font.size = Pt(10.5)
        style.paragraph_format.space_after = Pt(4)
        style.paragraph_format.line_spacing = 1.15
        style.paragraph_format.left_indent = Inches(0.42)
        style.paragraph_format.first_line_indent = Inches(-0.18)

    footer_p = section.footer.paragraphs[0]
    footer_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = footer_p.add_run("安居哨兵作品说明书")
    set_run_font(run, size=9, color=MUTED)


def add_cover(doc: Document, title: str):
    doc.add_paragraph()
    doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run(title)
    set_run_font(run, size=22, bold=True, color=RGBColor(15, 23, 42))

    subtitle = doc.add_paragraph()
    subtitle.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = subtitle.add_run("作品说明书（填写版）")
    set_run_font(run, size=14, color=ACCENT, bold=True)
    subtitle.paragraph_format.space_before = Pt(8)
    subtitle.paragraph_format.space_after = Pt(22)

    meta = doc.add_table(rows=3, cols=2)
    meta.style = "Table Grid"
    patch_table_borders(meta)
    set_table_width(meta, [4.2, 10.8])
    rows = [
        ("作品类型", "嵌入式系统 / 居家安全照护 / 微信小程序"),
        ("核心平台", "PSoC Edge E84 + RT-Thread + 小智语音 + 微信云开发"),
        ("说明", "本文档已避开公开材料不应出现的身份与密钥信息，可作为模板填写基础稿。"),
    ]
    for r, (k, v) in enumerate(rows):
        meta.cell(r, 0).text = k
        meta.cell(r, 1).text = v
        for c in range(2):
            cell = meta.cell(r, c)
            set_cell_margins(cell)
            cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
            if c == 0:
                set_cell_shading(cell, TABLE_HEADER_FILL)
            for p in cell.paragraphs:
                p.paragraph_format.space_after = Pt(0)
                set_paragraph_font(p, size=10.5, color=BODY, bold=(c == 0))

    doc.add_page_break()


def split_markdown_table(lines, start):
    table_lines = []
    i = start
    while i < len(lines) and lines[i].strip().startswith("|"):
        table_lines.append(lines[i].strip())
        i += 1
    rows = []
    for idx, raw in enumerate(table_lines):
        cells = [c.strip() for c in raw.strip("|").split("|")]
        if idx == 1 and all(re.fullmatch(r":?-{2,}:?", c) for c in cells):
            continue
        rows.append(cells)
    return rows, i


def add_markdown_table(doc, rows):
    if not rows:
        return
    col_count = max(len(r) for r in rows)
    table = doc.add_table(rows=len(rows), cols=col_count)
    table.style = "Table Grid"
    patch_table_borders(table)
    content_width_cm = 21 - 2.3 - 2.3
    max_len = [1] * col_count
    for row in rows:
        for i, cell_text in enumerate(row):
            max_len[i] = max(max_len[i], min(max(len(cell_text), 1), 28))
    total = sum(max_len)
    widths = [max(1.8, content_width_cm * val / total) for val in max_len]
    scale = content_width_cm / sum(widths)
    widths = [w * scale for w in widths]
    for r, row in enumerate(rows):
        prevent_row_split(table.rows[r])
        for c in range(col_count):
            cell = table.cell(r, c)
            cell.text = row[c] if c < len(row) else ""
            set_cell_margins(cell)
            cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
            if r == 0:
                set_cell_shading(cell, TABLE_HEADER_FILL)
            for p in cell.paragraphs:
                p.paragraph_format.space_after = Pt(0)
                p.paragraph_format.line_spacing = 1.08
                set_paragraph_font(p, size=9.2 if col_count >= 4 else 9.6, color=BODY, bold=(r == 0))
    set_table_width(table, widths)
    doc.add_paragraph()


def add_note_paragraph(doc, text):
    table = doc.add_table(rows=1, cols=1)
    table.style = "Table Grid"
    patch_table_borders(table)
    set_table_width(table, [16.4])
    cell = table.cell(0, 0)
    set_cell_shading(cell, NOTE_FILL)
    set_cell_margins(cell, top=110, bottom=110, start=160, end=160)
    p = cell.paragraphs[0]
    format_inline_code(p, text)
    for run in p.runs:
        run.italic = True
        run.font.color.rgb = MUTED
    p.paragraph_format.space_after = Pt(0)
    doc.add_paragraph()


def add_content_from_markdown(doc: Document, markdown: str):
    lines = markdown.splitlines()
    i = 0
    title = None
    skip_next_title_text = False

    while i < len(lines):
        raw = lines[i]
        line = raw.strip()
        if not line:
            i += 1
            continue

        if line.startswith("# "):
            heading = line[2:].strip()
            if heading == "作品名称":
                j = i + 1
                while j < len(lines) and not lines[j].strip():
                    j += 1
                if j < len(lines):
                    title = lines[j].strip()
                    skip_next_title_text = True
                i += 1
                continue
            doc.add_paragraph(heading, style="Heading 1")
            i += 1
            continue

        if skip_next_title_text and line == title:
            skip_next_title_text = False
            i += 1
            continue

        if line.startswith("## "):
            doc.add_paragraph(line[3:].strip(), style="Heading 2")
            i += 1
            continue

        if line.startswith("### "):
            doc.add_paragraph(line[4:].strip(), style="Heading 3")
            i += 1
            continue

        if line.startswith("|"):
            rows, i = split_markdown_table(lines, i)
            add_markdown_table(doc, rows)
            continue

        if line.startswith("可插入图片建议") or line.startswith("注：") or line.startswith("【图："):
            add_note_paragraph(doc, line)
            i += 1
            continue

        if re.match(r"^\d+\.\s+", line):
            p = doc.add_paragraph()
            format_inline_code(p, line)
            p.paragraph_format.left_indent = Cm(0.8)
            p.paragraph_format.first_line_indent = Cm(-0.35)
            p.paragraph_format.space_after = Pt(4)
            p.paragraph_format.line_spacing = 1.15
            i += 1
            continue

        if line.startswith("- "):
            p = doc.add_paragraph(style="List Bullet")
            format_inline_code(p, line[2:].strip())
            i += 1
            continue

        p = doc.add_paragraph()
        format_inline_code(p, line)
        p.paragraph_format.first_line_indent = Cm(0.74)
        p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
        i += 1

    return title


def main():
    markdown = MD_PATH.read_text(encoding="utf-8")
    title_match = re.search(r"# 作品名称\s+(.+?)\s+# 摘要", markdown, flags=re.S)
    title = title_match.group(1).strip().splitlines()[0] if title_match else "安居哨兵作品说明书"

    doc = Document()
    setup_document(doc)
    add_cover(doc, title)
    add_content_from_markdown(doc, markdown)
    doc.core_properties.title = title
    doc.core_properties.subject = "作品说明书填写版"
    doc.core_properties.author = ""
    doc.save(OUT_PATH)
    print(OUT_PATH)


if __name__ == "__main__":
    main()
