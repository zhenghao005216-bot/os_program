# -*- coding: utf-8 -*-
from pathlib import Path

from docx import Document
from docx.enum.table import WD_CELL_VERTICAL_ALIGNMENT, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor


ROOT = Path(__file__).resolve().parents[1]
OUT_ROOT = ROOT / "学号_姓名_OS实验报告"
WORD_DIR = OUT_ROOT / "Word版报告"
PDF_DIR = OUT_ROOT / "PDF版报告"
OUT_DOCX = WORD_DIR / "学号_姓名_OS实验报告.docx"


def set_east_asian_font(run, font="宋体"):
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.rFonts
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:eastAsia"), font)


def set_cell_text(cell, text, bold=False, font_size=10.5, align=None):
    cell.text = ""
    p = cell.paragraphs[0]
    if align is not None:
        p.alignment = align
    run = p.add_run(text)
    run.bold = bold
    run.font.size = Pt(font_size)
    set_east_asian_font(run)
    cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER


def shade_cell(cell, fill):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:fill"), fill)
    tc_pr.append(shd)


def set_cell_margins(table, top=80, start=120, bottom=80, end=120):
    tbl_pr = table._tbl.tblPr
    mar = tbl_pr.first_child_found_in("w:tblCellMar")
    if mar is None:
        mar = OxmlElement("w:tblCellMar")
        tbl_pr.append(mar)
    for name, value in [("top", top), ("start", start), ("bottom", bottom), ("end", end)]:
        node = mar.find(qn(f"w:{name}"))
        if node is None:
            node = OxmlElement(f"w:{name}")
            mar.append(node)
        node.set(qn("w:w"), str(value))
        node.set(qn("w:type"), "dxa")


def set_table_width(table, widths_in):
    table.autofit = False
    for row in table.rows:
        for idx, width in enumerate(widths_in):
            cell = row.cells[idx]
            cell.width = Inches(width)
            tc_pr = cell._tc.get_or_add_tcPr()
            tc_w = tc_pr.tcW
            if tc_w is None:
                tc_w = OxmlElement("w:tcW")
                tc_pr.append(tc_w)
            tc_w.set(qn("w:w"), str(int(width * 1440)))
            tc_w.set(qn("w:type"), "dxa")


def add_toc(paragraph):
    run = paragraph.add_run()
    fld_begin = OxmlElement("w:fldChar")
    fld_begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = 'TOC \\o "1-3" \\h \\z \\u'
    fld_sep = OxmlElement("w:fldChar")
    fld_sep.set(qn("w:fldCharType"), "separate")
    text = OxmlElement("w:t")
    text.text = "请在 Word 中右键此处选择“更新域”生成目录。"
    fld_end = OxmlElement("w:fldChar")
    fld_end.set(qn("w:fldCharType"), "end")
    run._r.append(fld_begin)
    run._r.append(instr)
    run._r.append(fld_sep)
    run._r.append(text)
    run._r.append(fld_end)


def add_para(doc, text="", style=None):
    p = doc.add_paragraph(style=style)
    r = p.add_run(text)
    set_east_asian_font(r)
    return p


def add_bullets(doc, items):
    for item in items:
        p = doc.add_paragraph(style="List Bullet")
        r = p.add_run(item)
        set_east_asian_font(r)


def add_numbered(doc, items):
    for item in items:
        p = doc.add_paragraph(style="List Number")
        r = p.add_run(item)
        set_east_asian_font(r)


def add_code(doc, code):
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(3)
    p.paragraph_format.space_after = Pt(6)
    p_pr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:fill"), "F4F6F9")
    p_pr.append(shd)
    for line in code.strip("\n").split("\n"):
        r = p.add_run(line + "\n")
        r.font.name = "Consolas"
        r.font.size = Pt(9)
        r.font.color.rgb = RGBColor(30, 30, 30)
        set_east_asian_font(r, "Consolas")


def add_key_table(doc, rows, widths=(1.55, 4.95)):
    table = doc.add_table(rows=len(rows), cols=2)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    set_cell_margins(table)
    set_table_width(table, widths)
    for i, (key, value) in enumerate(rows):
        set_cell_text(table.cell(i, 0), key, bold=True)
        set_cell_text(table.cell(i, 1), value)
        shade_cell(table.cell(i, 0), "F2F4F7")
    return table


def add_compare_table(doc, headers, rows, widths):
    table = doc.add_table(rows=1, cols=len(headers))
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    set_cell_margins(table)
    set_table_width(table, widths)
    for i, header in enumerate(headers):
        set_cell_text(table.cell(0, i), header, bold=True, align=WD_ALIGN_PARAGRAPH.CENTER)
        shade_cell(table.cell(0, i), "E8EEF5")
    for row in rows:
        cells = table.add_row().cells
        for i, value in enumerate(row):
            align = WD_ALIGN_PARAGRAPH.CENTER if i == 0 else None
            set_cell_text(cells[i], str(value), align=align)
    return table


def setup_styles(doc):
    section = doc.sections[0]
    section.top_margin = Inches(1)
    section.bottom_margin = Inches(1)
    section.left_margin = Inches(1)
    section.right_margin = Inches(1)
    section.header_distance = Inches(0.492)
    section.footer_distance = Inches(0.492)

    normal = doc.styles["Normal"]
    normal.font.name = "Calibri"
    normal.font.size = Pt(11)
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    normal.paragraph_format.space_after = Pt(6)
    normal.paragraph_format.line_spacing = 1.1

    for name, size, color, before, after in [
        ("Heading 1", 16, "2E74B5", 16, 8),
        ("Heading 2", 13, "2E74B5", 12, 6),
        ("Heading 3", 12, "1F4D78", 8, 4),
    ]:
        style = doc.styles[name]
        style.font.name = "Calibri"
        style.font.size = Pt(size)
        style.font.color.rgb = RGBColor.from_string(color)
        style._element.rPr.rFonts.set(qn("w:eastAsia"), "黑体")
        style.paragraph_format.space_before = Pt(before)
        style.paragraph_format.space_after = Pt(after)


def add_cover(doc):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(72)
    r = p.add_run("《操作系统》课程实验报告")
    r.font.size = Pt(24)
    r.bold = True
    set_east_asian_font(r, "黑体")

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("基础实验与综合探索实验")
    r.font.size = Pt(14)
    set_east_asian_font(r)

    rows = [
        ("学号", "________"),
        ("姓名", "________"),
        ("班级", "计算机科学与技术1班"),
        ("指导教师", "杨灿"),
        ("完成日期", "2026年5月31日"),
    ]
    table = doc.add_table(rows=len(rows), cols=2)
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    set_cell_margins(table, top=120, bottom=120)
    set_table_width(table, (1.6, 3.4))
    for i, (key, value) in enumerate(rows):
        set_cell_text(table.cell(i, 0), key, bold=True, font_size=12, align=WD_ALIGN_PARAGRAPH.CENTER)
        set_cell_text(table.cell(i, 1), value, font_size=12, align=WD_ALIGN_PARAGRAPH.CENTER)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(36)
    r = p.add_run("说明：本文以本次 C 语言模拟项目为基础整理，内容偏实验过程和个人理解。")
    r.font.size = Pt(10.5)
    r.font.color.rgb = RGBColor(85, 85, 85)
    set_east_asian_font(r)
    doc.add_page_break()


def add_body(doc):
    add_para(doc, "目录", style="Heading 1")
    add_toc(doc.add_paragraph())
    doc.add_page_break()

    add_para(doc, "基础实验", style="Heading 1")
    add_para(doc, "本次基础实验主要是用 C 语言模拟操作系统中的几个核心功能。因为这些内容在真实操作系统中比较复杂，所以我采用了“输入参数、模拟执行、输出结果”的方式来完成。程序入口采用菜单结构，方便分别测试调度、内存管理、同步和文件系统。")
    add_key_table(doc, [
        ("开发语言", "C 语言"),
        ("主要工具", "GCC、Make、pthread"),
        ("运行方式", "make 后运行 ./build/os_lab，Windows 下也可运行 build\\os_lab.exe"),
        ("项目结构", "src 目录保存源码，docs 目录保存报告，build 目录保存编译产物"),
    ])

    add_para(doc, "实验1：处理机调度", style="Heading 1")
    add_para(doc, "1.1 实验目的", style="Heading 2")
    add_para(doc, "通过模拟 FCFS、SJF、RR 和优先级调度，理解不同调度算法对进程等待时间和周转时间的影响。这个实验的重点不是完全复现真实内核，而是把调度决策过程清楚地表现出来。")
    add_para(doc, "1.2 实验设计与实现", style="Heading 2")
    add_bullets(doc, [
        "每个进程包含进程号、到达时间、服务时间、优先级、剩余时间、完成时间等字段。",
        "FCFS 按到达顺序执行，适合理解最基本的非抢占式调度。",
        "SJF 每次选择当前已到达且服务时间最短的进程。",
        "RR 使用就绪队列和时间片，进程没有运行完就重新进入队尾。",
        "优先级调度使用“数值越小优先级越高”的规则。",
    ])
    add_para(doc, "程序会输出进程运行顺序、完成时间、周转时间、等待时间，以及平均周转时间和平均等待时间。")
    add_code(doc, """typedef struct {
    int pid;
    int arrival;
    int burst;
    int priority;
    int remaining;
    int completion;
    int turnaround;
    int waiting;
    int done;
} Process;""")
    add_para(doc, "1.3 实验结果与分析", style="Heading 2")
    add_compare_table(doc, ["算法", "特点", "个人理解"], [
        ["FCFS", "实现简单，按先来先服务", "如果前面是长进程，后面的短进程会等很久"],
        ["SJF", "优先运行短作业", "平均等待时间通常较低，但长作业可能不太公平"],
        ["RR", "按时间片轮转", "更适合分时系统，响应比较均衡"],
        ["优先级", "按优先级选择进程", "能体现任务重要程度，但低优先级可能饥饿"],
    ], (1.2, 2.0, 3.3))
    add_para(doc, "通过实验我感觉 FCFS 最容易理解，但性能不一定好；SJF 在测试数据中经常能降低平均等待时间；RR 的结果和时间片大小关系很大，时间片太小会频繁切换，太大又接近 FCFS。")

    add_para(doc, "实验2：内存管理", style="Heading 1")
    add_para(doc, "2.1 实验目的", style="Heading 2")
    add_para(doc, "通过动态分区管理和页面置换模拟，理解连续内存分配、空闲分区回收、缺页和页面淘汰这些概念。")
    add_para(doc, "2.2 实验设计与实现", style="Heading 2")
    add_bullets(doc, [
        "动态分区实验统一使用 KB 作为模拟单位，例如 1024 表示 1MB。",
        "分区表记录起始地址、大小、进程号和空闲状态。",
        "首次适应 FF 从低地址开始找第一个可用空闲分区。",
        "最佳适应 BF 选择满足要求且剩余空间最小的空闲分区。",
        "页面置换支持 FIFO 和 LRU，能够统计缺页次数和缺页率。",
    ])
    add_code(doc, """typedef struct {
    int start;
    int size;
    int pid;
    int free;
} Block;""")
    add_para(doc, "2.3 实验结果与分析", style="Heading 2")
    add_para(doc, "在动态分区中，分配时如果空闲分区比申请空间大，就会把它切成“已分配部分”和“剩余空闲部分”。回收时如果相邻分区都是空闲，就进行合并，这样可以减少外部碎片。")
    add_para(doc, "页面置换中，FIFO 的实现比较直接，但它只看进入内存的先后顺序，不考虑最近是否使用；LRU 更符合程序局部性，所以在常见访问串中缺页率可能更低。")

    add_para(doc, "实验3：进程同步与并发控制", style="Heading 1")
    add_para(doc, "3.1 实验目的", style="Heading 2")
    add_para(doc, "使用 pthread、互斥锁和信号量模拟经典同步问题，理解并发程序中为什么需要互斥、同步和死锁预防。")
    add_para(doc, "3.2 实验设计与实现", style="Heading 2")
    add_bullets(doc, [
        "生产者—消费者：使用循环缓冲区，empty 和 full 两个信号量控制缓冲区数量，mutex 保护共享下标。",
        "读者—写者：多个读者可以同时读，写者写入时独占共享数据。",
        "哲学家进餐：每根筷子用一个互斥锁，并限制最多 4 位哲学家同时尝试拿筷子，避免死锁。",
    ])
    add_code(doc, """sem_wait(&pc_buffer.empty);
pthread_mutex_lock(&pc_buffer.mutex);
/* 写入缓冲区 */
pthread_mutex_unlock(&pc_buffer.mutex);
sem_post(&pc_buffer.full);""")
    add_para(doc, "3.3 实验结果与分析", style="Heading 2")
    add_para(doc, "这个实验让我比较直观地看到，线程同时运行时输出顺序不是固定的。如果不加锁，多个线程访问同一个变量或缓冲区就容易出错。信号量比较适合表示“资源数量”，互斥锁比较适合保护临界区。")

    add_para(doc, "实验4：文件系统", style="Heading 1")
    add_para(doc, "4.1 实验目的", style="Heading 2")
    add_para(doc, "设计一个简易文件系统或目录管理模块，理解文件创建、读写、删除和空闲空间管理。")
    add_para(doc, "4.2 实验设计与实现", style="Heading 2")
    add_key_table(doc, [
        ("块大小", "32 字节"),
        ("块数量", "64 块"),
        ("最大文件数", "16 个"),
        ("空闲空间管理", "位图，1 表示占用，0 表示空闲"),
    ])
    add_para(doc, "文件目录项保存文件名、文件大小、占用块号和使用状态。写文件时按空闲块顺序分配空间，删除文件时释放对应块并更新位图。虽然这个文件系统很小，但基本体现了目录和磁盘块之间的映射关系。")
    add_code(doc, """typedef struct {
    char name[VFS_MAX_NAME];
    int size;
    int block_count;
    int blocks[VFS_MAX_FILE_BLOCKS];
    int used;
} FileEntry;""")
    add_para(doc, "4.3 实验结果与分析", style="Heading 2")
    add_para(doc, "测试时可以创建文件、写入文本、读取内容、查看目录和位图。删除文件后，位图中对应的块会从 1 变回 0。这个过程让我更容易理解文件内容不是简单放在“文件名”里，而是需要目录项记录它实际占用的存储块。")

    add_para(doc, "扩展实验", style="Heading 1")
    add_para(doc, "实验5：调度优化、实时调度与性能分析", style="Heading 1")
    add_para(doc, "5.1 选题动机与创新点", style="Heading 2")
    add_para(doc, "基础实验完成后，我继续加入了一个综合探索模块。主要想在原有模拟功能上进一步比较算法效果，而不是只停留在“能运行”。扩展部分包括 HRRN、动态优先级老化、EDF/RM 实时调度、随机负载性能测试和并发性能对比。")
    add_para(doc, "5.2 实验设计与实现", style="Heading 2")
    add_bullets(doc, [
        "HRRN 最高响应比优先：综合考虑等待时间和服务时间，缓解短作业优先对长作业不公平的问题。",
        "动态优先级老化：等待时间越长，有效优先级越高，用来减少低优先级进程长期等待。",
        "EDF 实时调度：优先执行绝对截止期最早的作业。",
        "RM 实时调度：周期越短优先级越高，适合周期任务分析。",
        "性能测试：随机生成同一组负载，对比不同调度算法的平均周转时间、等待时间和 CPU 利用率。",
        "并发优化：比较全局互斥锁计数和线程局部聚合计数的耗时。",
    ])
    add_para(doc, "5.3 实验结果与分析", style="Heading 2")
    add_compare_table(doc, ["扩展项目", "观察结果", "我的理解"], [
        ["HRRN", "等待越久响应比越高", "比单纯 SJF 更照顾长作业"],
        ["动态老化", "低优先级等待后会被提升", "可以减少饥饿问题"],
        ["EDF/RM", "能统计截止期错失数", "实时系统更关心是否按时完成"],
        ["并发优化", "局部聚合通常更快", "减少共享写入能明显降低锁竞争"],
    ], (1.4, 2.1, 3.0))
    add_para(doc, "5.4 扩展实验总结", style="Heading 2")
    add_para(doc, "扩展实验让我感觉操作系统实验不只是把算法写出来，还要能用数据说明算法之间的差异。例如调度算法需要比较平均等待时间，并发程序也要在保证正确的前提下考虑性能。")

    add_para(doc, "课程学习心得体会与总结", style="Heading 1")
    add_para(doc, "这次实验对我帮助比较大。以前学习处理机调度、页面置换、进程同步时，更多是背概念和公式；真正写程序后，才发现很多细节需要自己处理，比如进程到达时间、就绪队列、页框状态、锁的使用顺序等。")
    add_para(doc, "我觉得最有收获的是进程同步部分，因为线程运行顺序不固定，程序正确性不能靠“刚好没出错”。必须用互斥锁和信号量明确控制临界区和资源数量。文件系统部分虽然实现简单，但也让我理解了目录项、数据块和位图之间的关系。")
    add_para(doc, "总体来说，本实验让我把操作系统里的几个抽象概念转化成了可以运行、可以观察的程序。后续如果继续完善，我希望能加入图形化输出，或者把调度和内存管理结果保存成文件，方便写报告和对比分析。")

    add_para(doc, "参考文献", style="Heading 1")
    add_numbered(doc, [
        "汤小丹等：《计算机操作系统》，西安电子科技大学出版社。",
        "Silberschatz, Galvin, Gagne, Operating System Concepts.",
        "Linux pthread、semaphore 相关手册与课堂实验资料。",
    ])

    add_para(doc, "附录：核心源代码说明", style="Heading 1")
    add_para(doc, "完整源码位于项目 src 目录。由于源码较长，报告中只列出主要文件和作用，提交时可以将完整项目一起压缩保存。")
    add_compare_table(doc, ["文件", "主要作用"], [
        ["main.c", "主菜单入口，选择不同实验模块"],
        ["scheduler.c", "FCFS、SJF、RR、优先级调度"],
        ["memory.c", "动态分区管理和 FIFO/LRU 页面置换"],
        ["sync_demo.c", "生产者消费者、读者写者、哲学家进餐"],
        ["vfs.c", "简易文件系统和位图空闲空间管理"],
        ["advanced.c", "扩展实验：调度优化、实时调度、性能测试"],
    ], (1.6, 4.9))


def add_footer(doc):
    for section in doc.sections:
        p = section.footer.paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        r = p.add_run("操作系统实验报告")
        r.font.size = Pt(9)
        r.font.color.rgb = RGBColor(100, 100, 100)
        set_east_asian_font(r)


def main():
    WORD_DIR.mkdir(parents=True, exist_ok=True)
    PDF_DIR.mkdir(parents=True, exist_ok=True)
    doc = Document()
    setup_styles(doc)
    add_cover(doc)
    add_body(doc)
    add_footer(doc)
    props = doc.core_properties
    props.title = "《操作系统》课程实验报告"
    props.subject = "操作系统基础与扩展实验报告"
    props.author = "学生"
    props.comments = "按2025秋计科1班提交规范整理"
    doc.save(OUT_DOCX)
    print(OUT_DOCX)


if __name__ == "__main__":
    main()
