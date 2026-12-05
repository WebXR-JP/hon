"""Version-5 reusable navigation, chapter and lesson templates."""
from copy import deepcopy
import json
from learning_book import native_document,page,text,section,note,rule,image,SANS,INK,PURPLE,TINT

UPDATED_IDS=['book-tech','cover-tech','toc-tech','toc-editorial','chapter-tech','chapter-soft','body-tech','steps']

def write(path,data):
    data=deepcopy(data)
    if isinstance(data,dict):
        if 'document' in data:data['document']=native_document(data['document'])
        elif 'version' in data and 'pages' in data:data=native_document(data)
        if 'frames' in data:
            for f in data['frames']:f.pop('link',None)
    path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')

def standalone(doc,keys,title):
    d=deepcopy(doc);d['title']=title;d['pages']=[p for p in d['pages'] if p['key'] in keys]
    d.pop('navigation',None);d['masterStartPage']=1
    used={f['source'] for p in d['pages'] for f in p['frames'] if f['type']=='image'}
    d['assets']=[a for a in d['assets'] if a['source'] in used]
    for p in d['pages']:
        for f in p['frames']:
            if f.get('link',{}).get('pageKey'):f.pop('link')
            if f.get('text')=='目次へ戻る':f['text']=''
    return d

def build_templates(root,doc,manifest):
    pages={p['key']:p for p in doc['pages']}
    # Retain identifiers and version-5 primitives. Existing saved documents do not change.
    meta={
    'book-tech':('本一冊','はじめてのXRift Studio',f'操作を4手順ずつ進める、空・地形・海・モデルの配置・公開・招待までの{len(doc["pages"])}ページ'),
    'cover-tech':('基本','技術書の表紙','海辺のAI生成イラストと公式ロゴ、編集可能な日本語書名を使った紫の表紙'),
    'toc-tech':('基本','技術書の目次','章・節名と右揃えのページ番号を2段組でまとめた1ページの目次'),
    'toc-editorial':('基本','読みやすい目次','章名・節名・参照ページを揃えた、長い入門書にも使える目次'),
    'chapter-tech':('章・区切り','技術書の章扉','学習目標、準備、章内の読む順番をまとめた章の入口'),
    'chapter-soft':('章・区切り','章のはじまり','短い導入、読む順番、章を終えるとできることをまとめる'),
    'body-tech':('本文','技術書の本文','目標・実画面・4手順・完了確認を並べる'),
    'steps':('操作','ステップバイステップ','目標を示し、1ページ4手順と完了確認で進める'),
    'video-guide':('リファレンス','動画と本文の対応','公開済み動画のリンクと、対応する本文の参照ページを並べる'),
    }
    tocdoc=standalone(doc,doc['navigation']['tocPageKeys'],'技術書の目次')
    write(root/'resources/technical-book/toc-tech-sample.hon.json',tocdoc)
    # Explanation blocks are editable JSON resources, not generated manuscript.
    p=page('chapter-start','基本の操作方法','選んだ物を動かし、変更を試して戻します。操作した結果を確かめながら、好きな物を置けるようになりましょう。','第2章');f=p['frames']
    text(f,18,83,174,10,'この章でできるようになること',13,True)
    text(f,18,100,174,39,'Hierarchyで対象を選び、Inspectorの数値と画面の変化を見比べられます。複製やUndoで試し、自分のイメージに合わせて配置を変えられます。',11,family=SANS)
    text(f,18,145,174,10,'読む順番',13,True)
    for i,label in enumerate(['視点と選択の操作方法','位置と大きさの変更方法','複製とUndoの操作方法','好きなオブジェクトの配置方法']):
        text(f,18,163+i*17,10,9,str(i+1),11,True,color=PURPLE);text(f,33,163+i*17,159,9,label,11.5)
    note(f,241,'始める前に','床と開始位置を残した練習用ワールドを開きます。編集内容は自動保存されます。',28)
    chapterdoc=dict(version=5,title='章のはじまり',pageSize='A4',pages=[p],header=[],footer=[],assets=[],masterStartPage=1)
    for f in p['frames']:f.pop('link',None)
    write(root/'resources/technical-book/chapter-tech-sample.hon.json',chapterdoc)
    proc=standalone(doc,['new-project'],pages['new-project']['title'])
    # Keep the ninth reusable template; the book itself has no video-index page.
    vp=page('video-guide', '動画と本文の対応', '公開済みの基本操作教材と、本文の参照ページを並べる誌面の例です。', '教材の案内')
    y=83
    for v in manifest['lessons']:
        if v['mediaStatus']!='published-video':continue
        text(vp['frames'],18,y,24,9,v['slug'].replace('lesson-',''),9.5,True,color=PURPLE)
        text(vp['frames'],46,y,125,13,v['title'],10.2,True,link={'uri':v['url']})
        text(vp['frames'],176,y,16,9,str(v['bookPage']),10,align='right')
        y+=17
    vids=dict(version=5,title='動画と本文の対応',pageSize='A4',pages=[vp],header=[],footer=[],assets=[],masterStartPage=1)
    for id,(category,name,description) in meta.items():
        path=root/'resources/templates'/f'{id}.json'
        if path.exists() and id in UPDATED_IDS:
            history=root/'resources/template-history/2026-10-02'/path.name
            if not history.exists():history.parent.mkdir(parents=True,exist_ok=True);history.write_bytes(path.read_bytes())
        entry=dict(id=id,name=name,category=category,description=description,pageSize='A4',thumbnail='auto',templateVersion=2,tags=[name,'日本語','入門書','learning','navigation'])
        if id=='book-tech':entry['documentSource']=':/book/book.hon.json'
        elif id=='cover-tech':entry.update(documentSource=':/book/book.hon.json',pageSelection=[0],masterStartPage=2)
        elif id in ['toc-tech','toc-editorial']:entry['document']=tocdoc
        elif id in ['chapter-tech','chapter-soft']:entry['document']=chapterdoc
        elif id in ['body-tech','steps']:entry['document']=proc
        elif id=='video-guide':entry['document']=vids
        write(path,entry)
    # The same discovered asset registry works in a compiled build and in the external overlay.
    write(root/'resources/assets/beginner-book-images.json',[
        dict(id='beginner-image-'+str(i+1),kind='image',name=a['name'],category='XRift',description='XRift入門書の実画面・公式素材・QR。表紙はAI生成イラスト',tags=['XRift','入門','実画面','海辺','image','screenshot','seaside','tutorial'],source=a['source'],provenance='resources/technical-book/'+('beginner-review-2026-10-26.json' if '/beginner-' in a['source'] else 'operation-callouts-2026-10-25.json' if '/guide-' in a['source'] else 'rabbit-store-capture-2026-10-25.json' if '/rabbit-store-' in a['source'] else 'cover-prompt-v2.txt' if 'seaside-cover-art-v2' in a['source'] else 'cover-prompt.txt' if 'seaside-cover-art' in a['source'] else 'rabbit-texture-prompt.txt' if 'rabbit-texture' in a['source'] else 'live-capture-provenance.json' if '/live/' in a['source'] else 'seaside-provenance.json'),assets=[dict(source=a['source'],path=':/book/'+a['source'])])
        for i,a in enumerate(doc['assets'])
    ])
    block=dict(id='video-reference',name='動画への案内',category='参照',description='公開URLが確認できた教材だけに使う、動画と本文の案内',tags=['動画','参照','video','lesson'],frames=[])
    text(block['frames'],0,0,174,22,'',4,background=TINT)
    text(block['frames'],4,3,166,8,'動画  01-01  新しいプロジェクトを作る',10,True,color=PURPLE,link={'uri':'https://webxr-jp.github.io/xrift-studio/guide/lesson-01-01.html'})
    text(block['frames'],4,12,166,8,'公開教材を見て、同じ操作を試します。',9)
    write(root/'resources/blocks/video-reference.json',block)
    write(root/'resources/technical-book/template-map.json',dict(schemaVersion=1,templateVersion=2,book='book-tech',cover='cover-tech',contents='toc-tech',chapter='chapter-tech',procedure='steps',videoIndex='video-guide',videoReferenceBlock='video-reference',source='lesson-manifest-source.json',output='lesson-manifest.json',navigationExporter='scripts/export-learning-book.py'))
    print('Updated 8 stable template IDs; added video-guide and video-reference')
