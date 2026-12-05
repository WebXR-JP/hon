"""Bundle official XRift marks, real Studio screens and shared annotation blocks."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import urllib.request
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
ASSETS=ROOT/'resources/assets'
DEST=ASSETS/'xrift-studio'
DEST.mkdir(parents=True,exist_ok=True)

def save(path,data):
    path.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')

svg=urllib.request.urlopen('https://xrift.net/xrift.svg').read()
(DEST/'xrift-official.svg').write_bytes(svg)
paths=[]
for element in ET.fromstring(svg):
    tokens=re.findall(r'[MCZ]|-?\d+(?:\.\d+)?',element.attrib['d'])
    commands=[]; i=0
    while i<len(tokens):
        op=tokens[i];i+=1
        count={'M':2,'C':6,'Z':0}[op]
        values=list(map(float,tokens[i:i+count]));i+=count
        normalized=[round(v*100/886+(100-259*100/886)/2 if k%2 else v*100/886,7) for k,v in enumerate(values)]
        commands.append([op,*normalized])
    paths.append({'commands':commands,'fill':'#ffffff','stroke':'none'})
gallery=[dict(id='xrift-official-logo',name='XRift公式ロゴ（白）',category='技術ロゴ',kind='vector',
 description='公式SVGのパスを等比で移した白いロゴ。暗い背景で使用。色・縦横比を保ち余白を確保。',
 tags=['XRift','エックスリフト','ロゴ','公式','logo','brand','white'],paths=paths,
 url='https://xrift.net/assets',license='XRift公式ブランドアセットの利用ガイドライン。MIT素材ではありません。')]
badge_paths=[dict(commands=[['R',0,25,100,50]],fill='#18243e',stroke='none')]
for part in paths:
    badge_paths.append(dict(commands=[[c[0],*[round(v*.8+10,7) for v in c[1:]]] for c in part['commands']],fill='#ffffff',stroke='none'))
gallery.append(dict(id='xrift-official-logo-badge',name='XRift公式ロゴ・暗色背景付き',category='技術ロゴ',kind='vector',
 description='公式の白いロゴを余白付きの暗色背景に配置。白い紙面や素材一覧でも見える版。',tags=['XRift','エックスリフト','ロゴ','logo','brand','badge'],
 paths=badge_paths,url='https://xrift.net/assets',license='公式ロゴの利用ガイドライン。背景のみhonで追加。'))
records=[dict(file='xrift-official.svg',source='https://xrift.net/xrift.svg',terms='https://xrift.net/assets',
 method='Official SVG preserved; exact M/C/Z paths normalized uniformly to native vector coordinates',sha256=hashlib.sha256(svg).hexdigest())]

def asset(id,name,src,tags,source,license='XRift Studio README: MIT; own example scene screenshot'):
    filename=id+'.png'; shutil.copy2(src,DEST/filename)
    reference='assets/xrift-studio/'+filename
    gallery.append(dict(id=id,name=name,category='技術ロゴ' if 'icon' in id else 'UI',kind='image',
      source=reference,description='XRift Studioの実素材。説明用の誌面へ挿入できます。',tags=['XRift Studio','実画面','screenshot',*tags],
      license=license,url=source,assets=[dict(source=reference,path=':/library/'+reference)]))
    records.append(dict(file=filename,source=source,license=license,sha256=hashlib.sha256((DEST/filename).read_bytes()).hexdigest()))

studio=ROOT.parent/'xrift-studio'
asset('xrift-studio-official-icon','XRift Studio公式アプリアイコン',studio/'src-tauri/icons/128x128@2x.png',
 ['ロゴ','アイコン','logo','icon'],'https://github.com/WebXR-JP/xrift-studio/blob/main/src-tauri/icons/128x128%402x.png','XRift Studio README: MIT（第三者素材一覧に個別指定なし）')
screens=[
 ('editor','編集画面','guide-empty-editor',['全体','editor','layout']),
 ('path','歩道の設定画面','guide-path-transform',['歩道','位置','transform','path']),
 ('spawn','開始位置の設定画面','guide-spawn-position',['開始位置','Spawn Point','spawn']),
 ('play','動作確認の画面','guide-play-ready',['歩行','Play','play']),
 ('material','マテリアルを選ぶ画面','guide-material-dropdown',['色','material']),
 ('color','RGBで緑を選ぶ画面','guide-green-picker',['色','RGB','color']),
 ('sky','空を表示する画面','guide-sky-enabled',['空','skybox']),
 ('light','環境光を有効にする画面','guide-ambient-enabled',['明るさ','ambient','lighting']),
 ('publish','公開情報の設定画面','guide-publish-information',['公開','タイトル','publishing']),
 ('thumbnail','紹介画像を設定した画面','guide-thumbnail-ready',['サムネイル','thumbnail']),
 ('park','公園の完成例','guide-park-thumbnail',['公園','作例','park']),
 ('bench','ベンチの設定画面','guide-bench-seat',['ベンチ','bench'])]
for key,name,filename,tags in screens:
    asset('studio-screen-'+key,name,ROOT/'resources/technical-book/assets'/f'{filename}.png',tags,'Local XRift Studio my-first-park, captured 2026-10-01; resources/technical-book/guide-captures.json')
for key,name in [('terrain','地形ブラシ'),('assets','素材一覧'),('external-resources','外部素材の追加'),('sky-and-water','空と水の設定')]:
    src=studio/f'docs/guide/media/{key}.png'
    if src.exists():asset('studio-guide-'+key,name+'の実画面',src,[name,key,'guide'],'https://github.com/WebXR-JP/xrift-studio/blob/main/docs/guide/media/'+key+'.png','XRift Studio README: MIT; original guide screenshot')
save(ASSETS/'xrift-studio-media.json',gallery)
(DEST/'README.md').write_text('''# XRiftとXRift Studioの素材

XRiftロゴの出典は https://xrift.net/assets と https://xrift.net/xrift.svg です。公式の白いSVGを原形のまま保存し、honでは同じパスを等比変換した固定色ベクターとして表示します。色と縦横比を変更せず、余白と背景のコントラストを確保してください。XRiftの商標・ブランド素材をhonのMIT素材と扱わないでください。

Studioアイコンと公式ガイド画像の出典はWebXR-JP/xrift-studioです。同リポジトリREADMEはMITを明記しています。Studioの個別の第三者素材表も確認しました。撮影した公園の画像は自作の基本形状のみを使用しています。公開済みワールドの撮影ではありません。

実画面とロゴは生成AIで作っていません。provenance.txtにJSON形式で出典、加工、ハッシュを記録しています。スクリーンショットの拡大図は元の画素を切り抜いたものです。
''',encoding='utf-8')

INK='#11213a'; BLUE='#276de5'
def text(x,y,w,h,value,size=11,**kw):
    frame=dict(id='replace-at-load',type='text',x=x,y=y,width=w,height=h,text=value,fontFamily='@sans',fontSize=size,lineHeight=1.55,color=INK)
    frame.update(kw)
    return frame
# Preserve the exact cropped screenshots used by the shared materials.
from PIL import Image
with Image.open(DEST/'studio-screen-path.png') as source: source.crop((965,130,1263,414)).save(DEST/'studio-path-inset.png')
with Image.open(DEST/'studio-screen-spawn.png') as source: source.crop((965,130,1263,414)).save(DEST/'studio-spawn-inset.png')

blocks=[
 ('ui-action-label','操作番号と日本語の案内','操作画面に番号と日本語の意味を添える',[
 text(0,0,10,10,'1',12,color='#ffffff',background=BLUE,bold=True,align='center',borderRadius=5),text(14,0,104,10,'Spawn Pointを選ぶ',12,bold=True),text(14,12,104,16,'人が最初に立つ場所を選びます。',10)],['番号','操作','日本語','label','step']),
 ('transform-values','位置の入力値メモ','X・Y・Zの値を、実画面の横に添える',[
 text(0,0,118,9,'開始位置に入力する値',11,bold=True),text(0,12,36,18,'X\n0',11,background='#edf4ff',align='center'),text(41,12,36,18,'Y\n0.05',11,background='#edf4ff',align='center'),text(82,12,36,18,'Z\n5',11,background='#edf4ff',align='center'),text(0,34,118,16,'道の手前に置き、Playで立つ場所を確認します。',10)],['座標','入力値','transform','values']),
 ('screen-focus-frame','スクリーンショットの注目枠','画像の上に重ねて、操作する範囲を示す',[
 text(0,0,82,46,'',4,borderColor='#e35945',borderWidth=.8,borderRadius=1),text(0,0,10,10,'1',12,background='#e35945',color='#ffffff',bold=True,align='center')],['囲み','画面','注目','focus','annotation'])]
for id,name,description,frames,tags in blocks:save(ROOT/'resources/blocks'/f'{id}.json',dict(id=id,name=name,category='教材記号',description=description,tags=tags,frames=frames))
for filename,source,rect in [('studio-path-inset.png','studio-screen-path.png',[965,130,1263,414]),('studio-spawn-inset.png','studio-screen-spawn.png',[965,130,1263,414])]:
    records.append(dict(file=filename,source=source,method='Unmodified screenshot crop',rectangle=rect,sha256=hashlib.sha256((DEST/filename).read_bytes()).hexdigest()))
save(DEST/'provenance.txt',dict(date='2026-10-01',assets=records))
print(f'Updated {len(gallery)} assets and 3 shared blocks')
