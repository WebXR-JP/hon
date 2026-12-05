"""Reusable HON learning-book layouts and the XRift beginner manuscript.

Existing version-5 frame primitives remain editable. Stable page keys, lesson
metadata and PDF navigation are data, not hard-coded printed page numbers.
"""
from copy import deepcopy
from pathlib import Path
import json
import re
import shutil
from learning_materials import copy_learning_materials

INK='#171c24'; PURPLE='#72519a'; MUTED='#625d68'; PAPER='#fffdf8'; TINT='#f3eef7'; RULE='#d0c5d8'
SANS='Noto Sans JP'
seq=0

def uid(prefix='learn'):
    global seq
    seq+=1
    return f'{prefix}-{seq:05d}'

def text(fs,x,y,w,h,value,size=11,bold=False,family=SANS,color=INK,**kw):
    f=dict(id=uid(),type='text',x=x,y=y,width=w,height=h,text=value,fontFamily=family,fontSize=size,lineHeight=1.65,color=color,bold=bold)
    f.update(kw);fs.append(f);return f

def rule(fs,y,x=18,w=174):
    fs.append(dict(id=uid(),type='vector',asset='editorial-rule',x=x,y=y,width=w,height=5,color=RULE))

def image(fs,source,x,y,w,h):
    fs.append(dict(id=uid(),type='image',source=source,x=x,y=y,width=w,height=h,fit='contain'))

def page(key,title,intro='',chapter=''):
    fs=[];text(fs,0,0,210,297,'',4,background=PAPER)
    text(fs,18,10,174,8,chapter,8.5,True);rule(fs,19)
    text(fs,18,27,174,17,title,20.5,True,SANS)
    if intro:text(fs,18,48,174,29,intro,11,family=SANS)
    rule(fs,278);text(fs,18,285,50,7,'目次へ戻る',8,color=PURPLE,link={'pageKey':'toc-1'})
    text(fs,177,285,15,8,'{page}',8.5,color=PURPLE,align='right')
    return dict(id=key,key=key,title=title,frames=fs)

def section(fs,y,no,title,body,h=36):
    text(fs,18,y,8,9,str(no),11,True,color=PURPLE)
    text(fs,30,y,162,10,title,13,True)
    text(fs,30,y+13,162,h,body,10.6,family=SANS)
    return y+13+h+7

def note(fs,y,title,body,h=31):
    text(fs,18,y,174,h,'',4,background='#f7f4ff',borderRadius=3,borderColor='#9b79d5',borderWidth=0.3)
    text(fs,23,y+3,164,8,title,10.5,True,color=PURPLE)
    text(fs,23,y+13,164,h-14,body,9.5)

def create_book(root):
    """Load the editable manuscript; Python only resolves derived metadata."""
    global seq
    source=root/'resources/technical-book'
    doc=json.loads((source/'book.json').read_text())
    doc['pages']=[json.loads((source/path).read_text()) for path in doc['pages']]
    keys=[p['key'] for p in doc['pages']]
    frame_ids=[f['id'] for p in doc['pages'] for f in p['frames']]
    if len(set(keys))!=len(keys) or len(set(frame_ids))!=len(frame_ids):
        raise ValueError('Page keys and frame IDs must be unique across the book')
    seq=doc.pop('templateFrameSequence',10000)
    numbers={p['key']:i+1 for i,p in enumerate(doc['pages'])}
    for p in doc['pages']:
        for f in p['frames']:
            if f['type']=='text':
                f['text']=re.sub(r'\{p:([^}]+)\}',lambda m:str(numbers[m[1]]),f.get('text',''))
    sources=sorted({f['source'] for p in doc['pages'] for f in p['frames'] if f['type']=='image'})
    doc['assets']=[dict(source=s,name=Path(s).stem) for s in sources]
    manifest=json.loads((root/'resources/technical-book/lesson-manifest-source.json').read_text())
    manifest.update(bookTitle=doc['title'],pageCount=len(doc['pages']),chapters=doc['navigation']['chapters'])
    manifest['lessons']=[v for v in manifest['lessons'] if v.get('bookIncluded',True) and v['bookPageKey'] in numbers]
    manifest['publishedVideoCount']=sum(v['mediaStatus']=='published-video' for v in manifest['lessons'])
    manifest['writtenOnlyLessonCount']=sum(v['mediaStatus']!='published-video' for v in manifest['lessons'])
    for v in manifest['lessons']:
        v['bookPage']=numbers[v['bookPageKey']]
    for v in manifest.get('bookProcedures',[]):
        v['bookPage']=numbers[v['bookPageKey']]
    return doc,manifest


def native_document(doc):
    """Keep HON's strict version-5 schema; navigation lives in a sidecar."""
    d=deepcopy(doc);d.pop('navigation',None)
    for p in d['pages']:
        p.pop('key',None);p.pop('chapterId',None)
        for f in p['frames']:f.pop('link',None)
    return d


def navigation_manifest(doc):
    nav=deepcopy(doc['navigation']);nav['pages']=[dict(id=p['id'],title=p['title']) for p in doc['pages']];nav['links']=[];nav['pageReferences']=[]
    for p in doc['pages']:
        for f in p['frames']:
            link=f.get('link')
            if not link:continue
            item=dict(sourcePageId=p['id'],frameId=f['id'])
            if 'pageKey' in link:item['targetPageId']=link['pageKey']
            else:item['uri']=link['uri']
            nav['links'].append(item)
            if f.get('text','').isdigit() and f.get('align')=='right' and 'pageKey' in link:nav['pageReferences'].append(dict(frameId=f['id'],targetPageId=link['pageKey']))
    return nav


def build(root):
    doc,manifest=create_book(root)
    write=lambda path,value:(path.parent.mkdir(parents=True,exist_ok=True),path.write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n'))
    write(root/'resources/technical-book/book.hon.json',native_document(doc));write(root/'examples/first-xrift.hon.json',native_document(doc))
    write(root/'resources/technical-book/navigation.json',navigation_manifest(doc))
    write(root/'examples/first-xrift.navigation.json',navigation_manifest(doc))
    write(root/'resources/technical-book/lesson-manifest.json',manifest)
    for a in doc['assets']:
        dest=root/'examples'/a['source'];dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/'resources/technical-book'/a['source'],dest)
    copy_learning_materials(root, root/'examples')
    # Keep the phone-readable manuscript synchronized with every book rebuild.
    manuscript=[]
    for number,p in enumerate(doc['pages'],1):
        manuscript.append(f'【p{number}】{p["title"]}\n')
        for f in p['frames']:
            value=f.get('text','').strip()
            if value and value not in ('{page}','目次へ戻る'):
                manuscript.append(value+'\n')
        manuscript.append('\n')
    (root/'examples/first-xrift-manuscript.txt').write_text(''.join(manuscript).rstrip()+'\n')
    print(f'Authored {len(doc["pages"])} pages, {len(manifest["lessons"])} lesson mappings')
    return doc,manifest
