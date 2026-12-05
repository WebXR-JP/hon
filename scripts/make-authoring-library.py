#!/usr/bin/env python3
"""Generate shared blocks, vectors and the maintained XRift learning templates."""
from pathlib import Path
import json
from editorial_style import block_definition
ROOT=Path(__file__).resolve().parents[1]/'resources'
for part in ('templates','blocks','assets'): (ROOT/part).mkdir(parents=True,exist_ok=True)
def save(part,name,value):
 # Only learning_templates.build_templates may write the approved book layouts.
 if part=='templates': return
 (ROOT/part/(name+'.json')).write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
# Every path is hand-authored vector geometry on the same 100-unit canvas.
def path(commands,fill='none',width=3):return dict(commands=commands,fill=fill,stroke='currentColor',width=width)
def line(*pts):return [['M',*pts[0]]]+[['L',*p] for p in pts[1:]]
I={
 'cube':('Cube','立方体','3D',[path(line((50,14),(82,31),(82,69),(50,88),(18,69),(18,31),(50,14))),path(line((18,31),(50,50),(82,31))),path(line((50,50),(50,88)))]),
 'camera':('Camera','カメラ','3D',[path([['R',16,28,54,44]]),path(line((70,42),(88,30),(88,70),(70,58))),path([['E',30,36,26,26]])]),
 'light':('Light','ライト','3D',[path([['E',30,20,40,40]]),path(line((37,60),(37,74),(63,74),(63,60))),path(line((40,84),(60,84))),path(line((50,5),(50,12))),path(line((12,39),(23,39))),path(line((77,39),(88,39)))]),
 'material':('Material','マテリアル','3D',[path([['E',18,18,64,64]]),path([['M',20,58],['Q',50,10,79,42]]),path([['M',35,76],['Q',56,40,77,58]])]),
 'texture':('Texture','テクスチャ','3D',[path([['R',18,18,64,64]]),path([['R',18,18,32,32],['R',50,50,32,32]],'currentColor')]),
 'mesh':('Mesh','メッシュ','3D',[path(line((50,14),(84,73),(16,73),(50,14))),path(line((33,44),(67,44),(50,73),(33,44))),path(line((50,14),(50,73))),path(line((16,73),(67,44))),path(line((84,73),(33,44)))]),
 'scene':('Scene','シーン','3D',[path([['R',10,14,80,72]]),path(line((10,30),(90,30))),path(line((22,68),(39,45),(53,65),(67,42),(82,68))),path([['E',23,37,9,9]])]),
 'world':('World','ワールド','3D',[path([['E',15,15,70,70]]),path([['E',34,15,32,70]]),path(line((15,50),(85,50))),path([['M',23,29],['Q',50,43,77,29]]),path([['M',23,71],['Q',50,58,77,71]])]),
 'browser':('Browser','ブラウザー','Web',[path([['R',12,16,76,68]]),path(line((12,33),(88,33))),path([['E',19,23,3,3],['E',28,23,3,3],['E',37,23,3,3]])]),
 'cloud':('Cloud','クラウド','Web',[path([['M',25,75],['C',4,75,4,45,26,44],['C',25,13,69,8,75,42],['C',100,39,100,76,76,75],['Z']])]),
 'code':('Code','コード','プログラミング',[path(line((32,25),(12,50),(32,75))),path(line((68,25),(88,50),(68,75))),path(line((59,17),(41,83)))]),
 'terminal':('Terminal','ターミナル','プログラミング',[path([['R',10,18,80,64]]),path(line((23,36),(37,50),(23,64))),path(line((47,65),(72,65)))]),
 'database':('Database','データベース','Web',[path([['E',20,15,60,22]]),path([['M',20,26],['L',20,74],['C',20,89,80,89,80,74],['L',80,26]]),path([['M',20,48],['C',20,63,80,63,80,48]])]),
 'api':('API','API通信','Web',[path(line((18,31),(72,31),(62,20))),path(line((72,31),(62,42))),path(line((82,69),(28,69),(38,58))),path(line((28,69),(38,80))),path([['R',6,45,18,18],['R',76,43,18,18]])]),
 'download':('Download','ダウンロード','Web',[path(line((50,12),(50,66),(31,47))),path(line((50,66),(69,47))),path(line((20,65),(20,85),(80,85),(80,65)))]),
 'upload':('Upload','アップロード','Web',[path(line((50,70),(50,16),(31,35))),path(line((50,16),(69,35))),path(line((20,65),(20,85),(80,85),(80,65)))]),
 'link':('Link','リンク','Web',[path([['M',47,30],['C',65,3,95,26,74,48],['L',60,61]]),path([['M',53,70],['C',35,97,5,74,26,52],['L',40,39]]),path(line((36,65),(64,35)))]),
 'file':('File','ファイル','UI',[path(line((22,10),(62,10),(80,28),(80,90),(22,90),(22,10))),path(line((62,10),(62,28),(80,28))),path(line((35,49),(65,49))),path(line((35,63),(65,63)))]),
 'folder':('Folder','フォルダー','UI',[path(line((10,24),(41,24),(50,35),(90,35),(84,80),(16,80),(10,24)))]),
 'warning':('Warning','警告','教材記号',[path(line((50,10),(92,85),(8,85),(50,10))),path(line((50,36),(50,59))),path([['E',48,69,4,4]],'currentColor')]),
 'check':('Check','確認','教材記号',[path(line((18,51),(39,72),(83,25)),width=5)]),
 'tip':('Tip','ヒント','教材記号',[path([['M',34,64],['C',9,31,32,9,51,12],['C',87,12,84,50,65,64],['L',65,77],['L',34,77],['Z']]),path(line((39,86),(61,86)))]),
 'pointer':('Pointer','ポインター','UI',[path(line((23,10),(78,57),(54,60),(66,83),(52,90),(39,66),(23,82),(23,10)))]),
 'mouse':('Mouse','マウス','デバイス',[path([['M',25,39],['C',25,3,75,3,75,39],['L',75,65],['C',75,97,25,97,25,65],['Z']]),path(line((25,39),(75,39))),path(line((50,12),(50,39)))]),
 'keyboard':('Keyboard','キーボード','デバイス',[path([['R',8,27,84,48]]),path(line((20,39),(24,39))),path(line((36,39),(40,39))),path(line((52,39),(56,39))),path(line((68,39),(72,39))),path(line((20,51),(24,51))),path(line((36,51),(40,51))),path(line((52,51),(56,51))),path(line((68,51),(72,51))),path(line((31,63),(69,63)))]),
 'vr-headset':('VR Headset','VRヘッドセット','XR',[path([['M',13,34],['Q',50,23,87,34],['L',83,69],['L',60,69],['L',50,56],['L',40,69],['L',17,69],['Z']]),path([['E',23,39,20,18],['E',57,39,20,18]]),path(line((13,39),(5,45),(5,60),(16,64))),path(line((87,39),(95,45),(95,60),(84,64)))]),
 'ar-glasses':('AR Glasses','ARグラス','XR',[path([['R',13,35,30,27],['R',57,35,30,27]]),path([['M',43,45],['Q',50,37,57,45]]),path(line((13,39),(7,23))),path(line((87,39),(93,23)))]),
 'controller':('Controller','コントローラー','XR',[path([['M',20,33],['C',29,18,71,18,80,33],['L',91,69],['Q',93,87,72,73],['L',62,62],['L',38,62],['L',28,73],['Q',7,87,9,69],['Z']]),path(line((30,34),(30,54))),path(line((20,44),(40,44))),path([['E',65,36,6,6],['E',75,47,6,6]])]),
 'hand-tracking':('Hand Tracking','ハンドトラッキング','XR',[path([['M',28,81],['L',13,56],['Q',11,43,23,51],['L',32,60],['L',31,24],['Q',34,12,40,24],['L',41,48],['L',44,15],['Q',49,3,54,17],['L',54,46],['L',60,22],['Q',69,15,70,27],['L',66,52],['L',77,38],['Q',86,36,84,49],['L',76,77],['Q',72,95,47,90],['Z']])]),
 'arrow':('Arrow','矢印','矢印',[path(line((10,50),(87,50),(67,30))),path(line((87,50),(67,70)))]),
 'arrow-down':('Down Arrow','下向き矢印','矢印',[path(line((50,10),(50,87),(30,67))),path(line((50,87),(70,67)))]),
 'circle':('Circle','円','基本図形',[path([['E',15,15,70,70]])]),
 'rectangle':('Rectangle','四角形','基本図形',[path([['R',12,22,76,56]])]),
 'speech':('Speech','吹き出し','吹き出し',[path(line((12,16),(88,16),(88,69),(46,69),(24,88),(24,69),(12,69),(12,16)))]),
 'question':('Question','質問','教材記号',[path([['M',30,31],['C',31,5,79,6,73,34],['C',72,50,48,48,48,66]]),path([['E',46,77,5,5]],'currentColor')]),
 'transform':('Transform','座標軸','図解',[path(line((24,76),(24,16),(16,28))),path(line((24,16),(32,28))),path(line((24,76),(86,76),(74,68))),path(line((86,76),(74,84))),path(line((24,76),(63,37),(48,40))),path(line((63,37),(60,52)))]),
}
assets=[]
for id,(en,ja,category,paths) in I.items(): assets.append(dict(id=id,name=ja,category=category,description=en,tags=[en,ja,id],kind='vector',license='hon original vector geometry',paths=paths))
save('assets','technical-icons',assets)
# Official marks are external references, never generated imitations or bundled logos.
brands=[('blender','Blender','https://www.blender.org/about/logo/'),('unity','Unity','https://unity.com/legal/branding-trademarks'),('github','GitHub','https://github.com/logos'),('git','Git','https://git-scm.com/downloads/logos'),('vscode','Visual Studio Code','https://code.visualstudio.com/brand'),('html','HTML','https://www.w3.org/html/logo/'),('css','CSS','https://github.com/CSS-Next/logo.css'),('javascript','JavaScript','https://github.com/voodootikigod/logo.js'),('typescript','TypeScript','https://www.typescriptlang.org/branding'),('python','Python','https://www.python.org/community/logos/'),('rust','Rust','https://rust-lang.org/policies/media-guide/'),('cpp','C++','https://isocpp.org/'),('nodejs','Node.js','https://nodejs.org/en/about/branding'),('npm','npm','https://github.com/npm/logos'),('docker','Docker','https://www.docker.com/company/newsroom/media-resources/'),('webgl','WebGL','https://www.khronos.org/legal/trademarks/'),('webgpu','WebGPU','https://gpuweb.github.io/gpuweb/'),('gltf','glTF','https://www.khronos.org/legal/trademarks/')]
save('assets','brand-references',[dict(id='brand-'+id,name=name,category='技術ロゴ',description='出典を開いて利用条件を確認し、手元の素材を読み込む',tags=[name,id,'logo','ロゴ'],kind='external',url=url,license='外部参照。ロゴ画像は同梱しない。利用条件は各出典で確認。') for id,name,url in brands])
# Reusable quiet callouts: editorial rules and small symbols, not dashboard cards.
labels=[('point','POINT','要点','check'),('tip','TIP','ヒント','tip'),('note','NOTE','補足','file'),('warning','WARNING','注意','warning'),('important','IMPORTANT','重要','warning'),('try','TRY','やってみる','pointer'),('check','CHECK','確認','check'),('question','QUESTION','質問','question'),('answer','ANSWER','答え','check'),('memo','MEMO','メモ','file'),('reference','REFERENCE','参照','link')]
for id,label,ja,symbol in labels:
 samples={'point':'素材を作る操作と、Entityへ割り当てる操作を分けて確認します。','tip':'選んだ物を見失ったら、SceneでFを押して近くへ寄ります。','note':'元のモデルを編集するために、書き出したGLBとは別に.blendも残します。','warning':'公開先を更新する前に、対象の作品と送信の状態を確認します。','important':'大きな変更の前に、保存済みを確認してプロジェクトを複製します。','try':'球のYだけを0.5増やし、横から見て高さの変化を確認します。','check':'入口から歩ける、看板を読める、ボタンを押せることをPlayで確かめます。','question':'Assetsに素材を作っただけで、展示物の色は変わるでしょうか？','answer':'変わりません。Mesh Rendererの素材スロットへ割り当てます。','memo':'変更した値と、確認した視点を一行で残しておきます。','reference':'詳しい操作は、XRift Studioの現行ユーザーガイドを参照します。'}
 save('blocks',id,block_definition(id,label,samples[id]))
print(f'Generated {len(labels)} common blocks, {len(assets)} original vectors, {len(brands)} external brand references')


# Regenerate only the nine maintained learning layouts.
from learning_book import create_book
from learning_templates import build_templates
book_root = Path(__file__).resolve().parents[1]
learning_document, learning_manifest = create_book(book_root)
build_templates(book_root, learning_document, learning_manifest)
