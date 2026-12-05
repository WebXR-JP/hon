#!/usr/bin/env python3
"""Render with HON, then add navigation without changing the native page artwork.

Needs a built HON executable and PyMuPDF (fitz). This deliberately does not
extend HON's version-5 document schema or manufacture non-native page rendering.
"""
import argparse
from copy import deepcopy
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import fitz
from learning_materials import copy_learning_materials, package_learning_materials

ROOT=Path(__file__).resolve().parents[1]
UPDATED=['book-tech','cover-tech','toc-tech','toc-editorial','chapter-tech','chapter-soft','body-tech','steps','video-guide']

def make_overlay(root,dest):
    """Load changed resources with the existing binary; compiled builds use qrc."""
    def rewrite(v):
        if isinstance(v,dict):return {k:rewrite(x) for k,x in v.items()}
        if isinstance(v,list):return [rewrite(x) for x in v]
        if isinstance(v,str) and v.startswith(':/book/'):
            return str(root/'resources/technical-book'/v[len(':/book/'):])
        return v
    for kind,names in [('templates',[x+'.json' for x in UPDATED]),('blocks',['video-reference.json','learning-goal.json']),('assets',['beginner-diagrams.json','beginner-book-images.json'])]:
        (dest/kind).mkdir(parents=True,exist_ok=True)
        for name in names:
            data=json.loads((root/'resources'/kind/name).read_text())
            (dest/kind/name).write_text(json.dumps(rewrite(data),ensure_ascii=False,indent=2)+'\n')
    return dest

def refresh_references(doc,nav):
    d=deepcopy(doc);pages={p['id']:i+1 for i,p in enumerate(d['pages'])}
    frames={f['id']:f for p in d['pages'] for f in p['frames']}
    for ref in nav['pageReferences']:
        if ref['frameId'] not in frames or ref['targetPageId'] not in pages:
            raise ValueError('Navigation is stale: regenerate after deleting referenced pages or frames')
        frames[ref['frameId']]['text']=str(pages[ref['targetPageId']])
    return d

def add_navigation(native_pdf,doc,nav,dest):
    pdf=fitz.open(native_pdf)
    if len(pdf)!=len(doc['pages']):raise ValueError('Native PDF page count differs from manuscript')
    pages={p['id']:i for i,p in enumerate(doc['pages'])}
    frames={f['id']:(i,f) for i,p in enumerate(doc['pages']) for f in p['frames']}
    count=0
    for l in nav['links']:
        if l['frameId'] not in frames:raise ValueError('Missing linked frame '+l['frameId'])
        page_no,f=frames[l['frameId']]
        h=min(f['height'],5.5) if doc['pages'][page_no]['id'].startswith('toc-') else f['height']
        r=fitz.Rect(f['x']*72/25.4,f['y']*72/25.4,(f['x']+f['width'])*72/25.4,(f['y']+h)*72/25.4)
        if 'targetPageId' in l:
            target=l['targetPageId']
            if target not in pages:raise ValueError('Missing destination page '+target)
            link=dict(kind=fitz.LINK_GOTO,from_=r,page=pages[target],to=fitz.Point(0,0))
        else:
            uri=l['uri']
            if not uri.startswith('https://'):raise ValueError('Only verified HTTPS links are accepted')
            link=dict(kind=fitz.LINK_URI,from_=r,uri=uri)
        link['from']=link.pop('from_');pdf[page_no].insert_link(link);count+=1
    titles={p['id']:p.get('title',p['id']) for p in doc['pages']}
    toc=[]
    if 'how-to-read' in pages:
        toc.append([1,titles['how-to-read'],pages['how-to-read']+1])
    toc.append([1,'目次',pages['toc-1']+1])
    for chapter in nav['chapters']:
        keys=chapter['pageKeys'];toc.append([1,chapter['id']+' '+chapter['title'],pages[keys[0]]+1])
        toc.extend([2,titles[k],pages[k]+1] for k in keys)
    if nav['appendices']:
        toc.append([1,'出典',pages[nav['appendices'][0]]+1])
    toc.extend([2,titles[k],pages[k]+1] for k in nav['appendices'])
    pdf.set_toc(toc);pdf.set_pagemode('UseOutlines')
    pdf.set_metadata({**pdf.metadata,'title':doc['title'],'subject':'XRift Studioの基本操作から公開して遊ぶまで','creator':'hon native renderer; navigation by HON learning-book exporter'})
    pdf.save(dest,garbage=4,deflate=True);pdf.close()
    final=fitz.open(dest)
    actual=sum(len(p.get_links()) for p in final)
    if actual!=count or len(final.get_toc())!=len(toc):raise ValueError('PDF navigation verification failed')
    return dict(pages=len(final),links=actual,bookmarks=len(toc),externalLinks=sum(l.get('uri') is not None for p in final for l in p.get_links()))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--hon',required=True,type=Path);ap.add_argument('--output',required=True,type=Path);ap.add_argument('--source',type=Path,default=ROOT/'examples/first-xrift.hon.json');ap.add_argument('--navigation',type=Path,default=ROOT/'examples/first-xrift.navigation.json');ap.add_argument('--catalog',type=Path);args=ap.parse_args()
    hon=args.hon.resolve();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    doc=json.loads(args.source.read_text());nav=json.loads(args.navigation.read_text());doc=refresh_references(doc,nav)
    env={**os.environ,'QT_QPA_PLATFORM':'offscreen','QT_QUICK_BACKEND':'software','XDG_CACHE_HOME':str(out/'.cache')}
    with tempfile.TemporaryDirectory(prefix='hon-learning-') as tmp:
        temp=Path(tmp);overlay=make_overlay(ROOT,temp/'library');stage=temp/'source';stage.mkdir()
        source=stage/'book.hon.json';source.write_text(json.dumps(doc,ensure_ascii=False,indent=2)+'\n')
        for a in doc['assets']:
            dest=stage/a['source'];dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(args.source.parent/a['source'],dest)
        layout=subprocess.run([str(hon),'--library',str(overlay),'--check-layout',str(source)],check=True,env=env,capture_output=True,text=True)
        (out/'layout-report.json').write_text(layout.stdout)
        subprocess.run([str(hon),str(source),'--library',str(overlay),'--export-book',str(temp/'native'),'--page-images'],check=True,env=env)
        shutil.copytree(temp/'native',out/'native',dirs_exist_ok=True)
        result=add_navigation(out/'native/book.pdf',doc,nav,out/'はじめてのXRift Studio.pdf')
        shutil.copy2(out/'native/book.hon.json',out/'はじめてのXRift Studio.hon.json')
        shutil.copy2(args.navigation,out/'はじめてのXRift Studio.navigation.json')
        shutil.copytree(out/'native/assets',out/'assets',dirs_exist_ok=True)
        if args.catalog:
            subprocess.run([str(hon),'--library',str(overlay),'--export-catalog',str(args.catalog.resolve())],check=True,env=env)
        if args.source.resolve() == (ROOT/'examples/first-xrift.hon.json').resolve():
            records=copy_learning_materials(ROOT,out)
            archive=package_learning_materials(out,records) if records else None
            result['learningMaterials']=[r['path'] for r in records]
            result['learningMaterialsArchive']=archive.name if archive else None
        (out/'verification.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n');print(json.dumps(result))

if __name__=='__main__':main()
