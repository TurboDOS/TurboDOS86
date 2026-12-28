import os,re,sys
SRC,OUT=sys.argv[1],sys.argv[2]
os.makedirs(OUT,exist_ok=True)
MAN={'users-guide':('UG',"Users-Guide","TurboDOS 1.4 User's Guide"),
 'z80-programmers-guide':('ZPG',"Z80-Programmers-Guide","TurboDOS 1.4 Z80 Programmer's Guide"),
 'z80-implementors-guide':('ZIG',"Z80-Implementors-Guide","TurboDOS 1.4 Z80 Implementor's Guide"),
 '8086-programmers-guide':('IPG',"8086-Programmers-Guide","TurboDOS 1.4 8086 Programmer's Guide"),
 '32-bit-programmers-guide':('386G',"32-Bit-Programmers-Guide","TurboDOS 86 32-Bit Programmer's Guide"),
 '8086-implementors-guide':('IIG',"8086-Implementors-Guide","TurboDOS 1.4 8086 Implementor's Guide"),
 'turbodos-pc-guide':('PCG',"TurboDOS-PC-Guide","TurboDOS/PC 1.0 Guide"),
 'tdfsd-guide':('FSG',"TDFSD-File-Server-Guide","TDFSD File Server Guide")}
TOP={'README.md':'Home','synopsis-of-changes.md':'Synopsis-of-Changes','turbodos-utilities-1986.md':'TurboDOS-Utilities-1986'}
BULLETINS=sorted((f for f in os.listdir(SRC) if re.fullmatch(r'release-1\.\d+-bulletin\.md',f)),reverse=True)   # newest first
for f in BULLETINS: TOP[f]=f'Release-{f.split("-")[1]}-Bulletin'
def chapter_page(fn,text):
    code=fn.split('-')[0]
    h=next(l for l in text.split('\n') if l.startswith('# '))[2:]
    t=re.sub(r'^(Chapter|Appendix) [0-9A-H]+: ','',h)
    t=re.sub(r"[’']",'',t); t=re.sub(r'[^A-Za-z0-9]+','-',t).strip('-')
    return f'{code}-{t}'
pages={}   # relpath -> pagename
order={}   # folder -> [(page,heading)]
for rel,name in TOP.items(): pages[rel]=name
for folder,(pre,mp,mt) in MAN.items():
    pages[f'{folder}/README.md']=mp
    order[folder]=[]
    for fn in sorted(os.listdir(f'{SRC}/{folder}')):
        if fn=='README.md': continue
        txt=open(f'{SRC}/{folder}/{fn}').read()
        pn=chapter_page(fn,txt); pages[f'{folder}/{fn}']=pn
        order[folder].append((pn,next(l for l in txt.split('\n') if l.startswith('# '))[2:]))
assert len(set(pages.values()))==len(pages)
def fix_links(text,rel):
    base=os.path.dirname(rel)
    def rep(m):
        label,target=m.group(1),m.group(2)
        if re.match(r'^[a-z]+:',target) or target.startswith('#'): return m.group(0)
        if target.startswith('../../'): return f'[{label}](https://github.com/TurboDOS/TurboDOS86/blob/main/{target[6:]})'   # a file of the repository
        if rel=='README.md' and target.startswith('../'): return f'[{label}](https://github.com/TurboDOS/TurboDOS86/blob/main/docs/{target[3:]})'   # a PDF
        path,_,anchor=target.partition('#')
        full=os.path.normpath(os.path.join(base,path))
        if full not in pages: return m.group(0)
        return f'[{label}]({pages[full]}'+('#'+anchor if anchor else '')+')'
    return re.sub(r'\[([^\]]*)\]\(([^)\s]+)\)',rep,text)
for rel,pn in pages.items():
    t=fix_links(open(f'{SRC}/{rel}').read(),rel)
    if rel=='README.md':
        t=t.replace('Converted from the original Software 2000 WordStar manuals.','Converted from the original Software 2000 WordStar manuals. Use the sidebar or the links below to browse.')
    out=[];code=False
    for line in t.split('\n'):
        if line.startswith('```'): code=not code
        elif not code and '$' in line:
            parts=re.split(r'(`[^`]*`)',line)
            line=''.join(p if p.startswith('`') else p.replace('$','\\$') for p in parts)
        out.append(line)
    t='\n'.join(out)
    open(f'{OUT}/{pn}.md','w').write(t)
# sidebar
sb=['**[Home](Home)**','']
for folder,(pre,mp,mt) in MAN.items():
    sb.append(f'**[{mt.replace("TurboDOS 1.4 ","").replace("TurboDOS 86 ","")}]({mp})**')
    sb+= [f'- [{h}]({p})' for p,h in order[folder]]
    sb.append('')
sb+=['**Other**']+[f'- [{f.split("-")[1]} Release Bulletin]({TOP[f]})' for f in BULLETINS]+['- [Synopsis of Changes](Synopsis-of-Changes)','- [Utilities (1986)](TurboDOS-Utilities-1986)','']
open(f'{OUT}/_Sidebar.md','w').write('\n'.join(sb))
import json; json.dump({'pages':pages,'order':order},open(f'{OUT}/../wiki_map.json','w'))
print(len(pages),'pages')
