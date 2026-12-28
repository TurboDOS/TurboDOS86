#!/usr/bin/env python3
"""Make a PDF (or a Word file) of every TurboDOS manual: see README.md here.

  docs/tools/build_pdfs.py docs/manuals docs/pdf          PDFs, with weasyprint
  docs/tools/build_pdfs.py docs/manuals OUTDIR docx       Word files

TurboDOS_Z80 package/mkpackage.py runs the part above "for folder,title" for the
quick start guides of the boards.
"""
import os,re,subprocess,sys,threading
from concurrent.futures import ThreadPoolExecutor
os.environ.setdefault('SOURCE_DATE_EPOCH','0')   # no build time in the fonts: the same text gives the same PDF
SRC,OUT=sys.argv[1],sys.argv[2]
WEASY=sys.argv[3] if len(sys.argv)>3 else 'weasyprint'
# third argument 'docx' builds editable Word files instead of PDFs
DOCX=WEASY=='docx'
# the edition line of the manuals, such as "Second Edition, with Release 1.45 updates, ..."
EDITION=''
if SRC and os.path.exists(f'{SRC}/README.md'):
    EDITION=re.search(r'(?m)^\*\*(Second Edition, [^\n]*?)\.?\*\*\s*$',open(f'{SRC}/README.md').read()).group(1)
TOOLS=os.path.dirname(os.path.abspath(__file__))
NEW='© 2026 Lodden Services, LLC. Not a Software 2000 publication.'   # footer of a manual that is not from Software 2000 (year None)
REFLOCK=threading.Lock()
def refdoc(year):
    ref=f'/tmp/pdfbuild/ref-{year}.docx'
    with REFLOCK:
        if not os.path.exists(ref):
            subprocess.run(['pandoc','-o','/tmp/pdfbuild/ref-base.docx','--print-default-data-file','reference.docx'],check=True,cwd='/tmp')
            subprocess.run([sys.executable,f'{TOOLS}/make_reference_docx.py','/tmp/pdfbuild/ref-base.docx',ref,year or 'new'],check=True)
    return ref
if not DOCX:
    fonts=subprocess.run(['fc-list',':','family'],capture_output=True,text=True,check=True).stdout
    for f in ('DejaVu Serif','DejaVu Sans','DejaVu Sans Mono','Inter'):
        if not re.search(rf'(?m)(^|,){f}(,|$)',fonts): sys.exit(f'The font {f} is missing: the PDFs would look different (see README.md)')
os.makedirs(OUT,exist_ok=True); os.makedirs('/tmp/pdfbuild',exist_ok=True)
MAN=[('users-guide',"TurboDOS 1.4 User's Guide",'1984','TurboDOS-1.4-Users-Guide'),
 ('z80-programmers-guide',"TurboDOS 1.4 Z80 Programmer's Guide",'1984','TurboDOS-1.4-Z80-Programmers-Guide'),
 ('z80-implementors-guide',"TurboDOS 1.4 Z80 Implementor's Guide",'1984','TurboDOS-1.4-Z80-Implementors-Guide'),
 ('8086-programmers-guide',"TurboDOS 1.4 8086 Programmer's Guide",'1984','TurboDOS-1.4-8086-Programmers-Guide'),
 ('32-bit-programmers-guide',"TurboDOS 86 32-Bit Programmer's Guide",None,'TurboDOS-86-32-Bit-Programmers-Guide'),
 ('8086-implementors-guide',"TurboDOS 1.4 8086 Implementor's Guide",'1984','TurboDOS-1.4-8086-Implementors-Guide'),
 ('turbodos-pc-guide',"TurboDOS/PC 1.0 Guide",'1985','TurboDOS-PC-1.0-Guide'),
 ('tdfsd-guide',"TDFSD File Server Guide",None,'TDFSD-File-Server-Guide')]
CSS='''
@page { size: Letter; margin: 0.75in 0.8in 0.8in 0.8in;
  @top-right { content: string(chap); font: 8pt Inter, sans-serif; color:#666 }
  @bottom-left { content: "Copyright YEAR Software 2000, Inc. All rights reserved.\\A Second Edition \\A9  2026 Lodden Services, LLC. Not an original Software 2000 publication."; white-space: pre; font: 7pt Inter, sans-serif; color:#666 }
  @bottom-right { content: counter(page); font: 8pt Inter, sans-serif; color:#666 } }
@page :first { @top-right{content:none} @bottom-right{content:none} }
body { font: 10pt/1.4 "DejaVu Serif", serif; }
h1 { string-set: chap content(); page-break-before: always; font: bold 18pt "DejaVu Sans", sans-serif; border-bottom: 2px solid #333; padding-bottom:4px }
h2 { font: bold 14pt "DejaVu Sans", sans-serif; margin-top:1.2em }
h3 { font: bold 11.5pt "DejaVu Sans", sans-serif; margin-top:1.1em; page-break-after: avoid }
pre { font: 8.3pt/1.25 "DejaVu Sans Mono", monospace; background:#f5f5f5; padding:6px 8px; white-space: pre; page-break-inside: avoid }
code { font-family: "DejaVu Sans Mono", monospace; font-size: 8.8pt }
table { border-collapse: collapse; margin: 0.6em 0; font-size: 8.8pt; width:100% }
th, td { border: 1px solid #999; padding: 3px 5px; vertical-align: top; text-align:left }
th { background:#e8e8e8 } tr { page-break-inside: avoid }
blockquote { border-left: 3px solid #c80; background:#fff6e5; margin: 0.8em 0; padding: 4px 10px }
header#title-block-header { page-break-after: always; text-align:center; padding-top: 2.6in }
header#title-block-header h1.title { page-break-before: avoid; border:none; font-size: 26pt; string-set: chap "" }
header#title-block-header p.subtitle, header#title-block-header p.date { font: 12pt "DejaVu Sans", sans-serif }
nav#TOC { page-break-after: always } nav#TOC ul { list-style:none; padding-left:0 } nav#TOC li { margin: 3px 0 }
nav#TOC a { color: black; text-decoration: none }
nav#TOC a::after { content: leader('.') target-counter(attr(href), page) }
a { color: #1a4f8b; text-decoration:none }
.newpage { page-break-before: always }
h3 { margin-top: 0.3em }
'''
def clean(md,drop_h1=False):
    lines=md.split('\n')
    # drop nav link at top
    while lines and (re.fullmatch(r'\[[^\]]+\]\([^)]+\.md\)',lines[0].strip()) or not lines[0].strip()): lines.pop(0)
    t='\n'.join(lines)
    # drop footer
    t=re.sub(r'\n---\n\n_Copyright[^\n]*_\n(\n_Software 2000[^\n]*_\n)?(\n_Second Edition[^\n]*_\n)?\s*$','\n',t)
    t=re.sub(r'\n---\n\n_TurboDOS manuals copyright[^\n]*_\n\s*$','\n',t)
    t=re.sub(r'\n---\n\n_© 2026[^\n]*_\n\s*$','\n',t)
    t=t.replace('](../../','](https://github.com/TurboDOS/TurboDOS86/blob/main/')   # files of the repository
    # md links -> plain text
    t=re.sub(r'\[([^\]]*)\]\([^)]*\.md(#[^)]*)?\)',r'\1',t)
    if drop_h1: t=re.sub(r'^# .*\n','',t,count=1)
    t=re.sub(r'(?m)^_Part of the Second Edition[^\n]*_\s*$\n?','',t)
    t=re.sub(r'(?m)^\[[^\]]+\]\([^)]*README\.md\)\s*$\n?','',t)
    t=re.sub(r'(?m)^All manuals\s*$\n?','',t)
    return t
FN=re.compile(r'^### (.+ Command|[CT]-Function \d+)$')
def page_per_entry(t):
    out=[];seen=set();prev=''
    for line in t.split('\n'):
        m=FN.match(line)
        if m:
            if line in seen: continue   # continuation heading from a page break
            seen.add(line)
            if not prev.startswith('# '): out+=['<div class="newpage"></div>','']
        out.append(line)
        if line.strip(): prev=line
    return '\n'.join(out)
def build(name,title,year,parts,subtitle=None,toc=True,edition=EDITION):
    md='\n\n'.join(parts)
    mdp=f'/tmp/pdfbuild/{name}.md'; open(mdp,'w').write(md)
    css=f'/tmp/pdfbuild/{name}.css'; open(css,'w').write(CSS.replace('YEAR',year) if year else re.sub(r'content: "Copyright YEAR[^"]*"',lambda m:'content: "'+NEW+'"',CSS))
    html=f'/tmp/pdfbuild/{name}.html'
    if DOCX:
        cmd=['pandoc',mdp,'-f','gfm-tex_math_dollars','-t','docx','--reference-doc',refdoc(year),'--lua-filter',f'{TOOLS}/pagebreak.lua','--metadata',f'title={title}','-o',f'{OUT}/{name}.docx']
        if subtitle: cmd+=['--metadata',f'subtitle={subtitle}']
        cmd+=['--metadata','date='+edition]
        if toc: cmd+=['--toc','--toc-depth=1','--metadata','toc-title=Contents']
        subprocess.run(cmd,check=True,cwd='/tmp')
        # ask Word to fill in the table of contents when the file is opened
        import zipfile,shutil
        src=f'{OUT}/{name}.docx'; tmp=src+'.tmp'
        with zipfile.ZipFile(src) as zi, zipfile.ZipFile(tmp,'w',zipfile.ZIP_DEFLATED) as zo:
            for it in zi.infolist():
                data=zi.read(it.filename)
                if it.filename=='word/settings.xml' and b'updateFields' not in data:
                    data=data.replace(b'</w:settings>',b'<w:updateFields w:val="true"/></w:settings>')
                zo.writestr(it,data)
        shutil.move(tmp,src); print('built',name+'.docx'); return
    cmd=['pandoc',mdp,'-f','gfm-tex_math_dollars','-t','html5','-s','--metadata',f'title={title}','-c',css,'-o',html]
    if subtitle: cmd+=['--metadata',f'subtitle={subtitle}']
    cmd+=['--metadata','date='+edition]
    if toc: cmd+=['--toc','--toc-depth=1']
    for attempt in range(3):
        r=subprocess.run(cmd,capture_output=True,text=True,cwd=os.path.dirname(os.path.abspath(OUT)) or '/')
        if r.returncode==0: break
        print('pandoc retry:',r.stderr.strip()[:300],file=sys.stderr)
    else: r.check_returncode()
    subprocess.run([WEASY,'-q',html,f'{OUT}/{name}.pdf'],check=True)
    print('built',name)
pool=ThreadPoolExecutor(os.cpu_count()); running=[]
def job(*a,**k): running.append(pool.submit(build,*a,**k))
for folder,title,year,name in MAN:
    front=open(f'{SRC}/{folder}/README.md').read()
    front=clean(front,drop_h1=True)
    front=re.split(r'\n## Contents\n',front)[0]
    # front: demote: cover lines + "## Notices"/"## About" -> h1 for TOC
    front=re.sub(r'(?m)^## ','# ',front)
    chs=sorted(f for f in os.listdir(f'{SRC}/{folder}') if f!='README.md')
    parts=[front]+[page_per_entry(clean(open(f'{SRC}/{folder}/{c}').read())) for c in chs]
    m=re.search(r'(?m)^_([A-Z][a-z]+ \d{4})_\s*$',front)
    date=m.group(1) if m else None
    front=re.sub(r'(?m)^_[A-Z][a-z]+ \d{4}_\s*$\n?','',front,count=1)
    edition=re.search(r'(?m)^_(First Edition, [^\n]*)_\s*$',front)
    front=re.sub(r'(?m)^_First Edition, [^\n]*_\s*$\n?','',front,count=1)
    front=re.sub(r'(?m)^_Second Edition, with Release 1\.\d+[^\n]*_\s*$\n?','',front,count=1)
    front=re.sub(r'(?m)^TurboDOS® is a registered trademark of Software 2000, Inc\.\s*$\n?','',front)
    parts[0]=front
    job(name,title,year,parts,subtitle=('Software 2000, Inc.' if year else 'A Linux file server for TurboDOS' if folder=='tdfsd-guide' else 'TurboDOS86 project')+(' · '+date if date else ''),edition=edition.group(1) if edition else EDITION)
# the bulletins of our own releases: "# title", then the date in italics
for f in sorted(os.listdir(SRC)):
    m=re.fullmatch(r'release-(1\.\d+)-bulletin\.md',f)
    if not m or m.group(1)=='1.43': continue
    b=clean(open(f'{SRC}/{f}').read(),drop_h1=True)
    date=re.search(r'(?m)^_([A-Z][a-z]+ (?:\d+, )?\d{4})_\s*$',b)
    if date: b=b.replace(date.group(0),'',1)
    job(f'TurboDOS-{m.group(1)}-Release-Bulletin',f'TurboDOS {m.group(1)} Release Bulletin',None,[re.sub(r'(?m)^## ','# ',b)],subtitle=date.group(1) if date else None,edition='Lodden Services, LLC')
job('TurboDOS-1.43-Release-Bulletin','TurboDOS 1.43 & TurboDOS/PC 1.08 Release Bulletin','1986',[re.sub(r'(?m)^## ','# ',clean(open(f'{SRC}/release-1.43-bulletin.md').read(),drop_h1=True))],subtitle='May 1986')
job('TurboDOS-Utilities-1986','TurboDOS Utilities: ATTACH, CAPTURE, RESET','1986',[re.sub(r'(?m)^## ','# ',clean(open(f'{SRC}/turbodos-utilities-1986.md').read(),drop_h1=True))],subtitle='Revision 1, January 13, 1986',toc=True)
for r in running: r.result()   # stops here with the error if one failed
pool.shutdown()
