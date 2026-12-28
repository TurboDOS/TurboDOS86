"""Make a Word reference document (styles, footer, header) for pandoc.
usage: python make_reference_docx.py BASE.docx OUT.docx YEAR
BASE.docx: pandoc -o BASE.docx --print-default-data-file reference.docx"""
import sys,copy
from docx import Document
from docx.shared import Pt,Inches,RGBColor
from docx.enum.text import WD_TAB_ALIGNMENT
from docx.oxml.ns import qn
from docx.oxml import OxmlElement
base,out,year=sys.argv[1:4]
d=Document(base)
st=d.styles
BYNAME={x.name:x for x in st}
from docx.enum.style import WD_STYLE_TYPE
if 'Source Code' not in BYNAME:
    sc0=st.add_style('Source Code',WD_STYLE_TYPE.PARAGRAPH); sc0.base_style=BYNAME['Normal']; BYNAME['Source Code']=sc0
def font(name,face=None,size=None,bold=None,color=None):
    s=BYNAME.get(name)
    if s is None: return None
    f=s.font
    if face:
        f.name=face
        s.element.get_or_add_rPr().get_or_add_rFonts().set(qn('w:eastAsia'),face)
    if size: f.size=Pt(size)
    if bold is not None: f.bold=bold
    if color: f.color.rgb=RGBColor.from_string(color)
    return s
for n in ['Normal','Body Text','First Paragraph','Compact']: font(n,'Cambria',10)
for n,sz in [('Title',26),('Subtitle',13),('Heading 1',18),('Heading 2',14),('Heading 3',12),('Heading 4',11)]:
    font(n,'Calibri',sz,True if n.startswith('Heading') or n=='Title' else None,'222222')
BYNAME['TOC Heading'].paragraph_format.page_break_before=True
h1=BYNAME['Heading 1']; h1.paragraph_format.page_break_before=True
for n in ['Heading 2','Heading 3']: BYNAME[n].paragraph_format.keep_with_next=True
sc=font('Source Code','Consolas',8)
if sc is not None:
    pf=sc.paragraph_format; pf.space_before=Pt(0); pf.space_after=Pt(0); pf.keep_together=True
vt=font('Verbatim Char','Consolas',8.5)
# table style: grid borders + shaded header
ts=BYNAME['Table']
tPr=ts.element.find(qn('w:tblPr'))
if tPr is None: tPr=OxmlElement('w:tblPr'); ts.element.append(tPr)
b=OxmlElement('w:tblBorders')
for e in ['top','left','bottom','right','insideH','insideV']:
    x=OxmlElement(f'w:{e}'); x.set(qn('w:val'),'single'); x.set(qn('w:sz'),'4'); x.set(qn('w:color'),'999999'); b.append(x)
for old in tPr.findall(qn('w:tblBorders')): tPr.remove(old)
tPr.append(b)
# page setup, footer, running header
sec=d.sections[0]
sec.page_width=Inches(8.5); sec.page_height=Inches(11)
for a in ['left_margin','right_margin']: setattr(sec,a,Inches(0.9))
sec.top_margin=Inches(0.8); sec.bottom_margin=Inches(0.8)
sec.different_first_page_header_footer=True
def field(p,instr,size):
    r=p.add_run(); r.font.size=Pt(size)
    for kind,txt in [('begin',None),('instr',instr),('separate',None),('t','1'),('end',None)]:
        if kind=='instr':
            e=OxmlElement('w:instrText'); e.set(qn('xml:space'),'preserve'); e.text=f' {txt} '
        elif kind=='t': e=OxmlElement('w:t'); e.text=txt
        else: e=OxmlElement('w:fldChar'); e.set(qn('w:fldCharType'),kind)
        r._r.append(e)
width=sec.page_width-sec.left_margin-sec.right_margin
fp=sec.footer.paragraphs[0]; fp.text=''
fp.paragraph_format.tab_stops.add_tab_stop(width,WD_TAB_ALIGNMENT.RIGHT)
if year=='new':     # a manual that is not from Software 2000
    r=fp.add_run('\u00a9 2026 Lodden Services, LLC. Not a Software 2000 publication.'); r.font.size=Pt(7); r.font.color.rgb=RGBColor(0x66,0x66,0x66)
else:
    r=fp.add_run(f'Copyright {year} by Software 2000, Inc. All rights reserved.'); r.font.size=Pt(7); r.font.color.rgb=RGBColor(0x66,0x66,0x66)
    r.add_break()
    r2=fp.add_run('Second Edition \u00a9 2026 Lodden Services, LLC. Not an original Software 2000 publication.'); r2.font.size=Pt(7); r2.font.color.rgb=RGBColor(0x66,0x66,0x66)
fp.add_run('\t'); field(fp,'PAGE',8)
hp=sec.header.paragraphs[0]; hp.text=''
hp.alignment=2
field(hp,'STYLEREF "Heading 1"',8)
d.save(out)
