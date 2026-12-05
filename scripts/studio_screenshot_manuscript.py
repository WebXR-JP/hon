"""Screenshot-led Japanese beginner manuscript. Crops always retain real UI pixels."""
import json
from pathlib import Path
from PIL import Image


def author(root, pages, text, image, panel, rule, add, ink, blue, muted):
    asset_dir = root / 'resources/technical-book/assets'
    crops = []

    def crop(name, box=None):
        if box is None:
            return name
        dest = name + '-detail-' + '-'.join(map(str, box))
        with Image.open(asset_dir / (name + '.png')) as source:
            source.convert('RGB').crop(box).save(asset_dir / (dest + '.png'))
        crops.append(dict(source=name + '.png', output=dest + '.png', rectangle=list(box)))
        return dest

    def page(title, lead, actions):
        fs = []
        number = len(pages) + 1
        section = ('公開の準備 / ゴール：作品の情報と紹介画像を整える' if title.startswith(('公開','公開前')) else
                   '動作確認 / ゴール：公園に立ち、道を歩けるようにする' if title in ('人が最初に立つ場所を決める','床に立てることを確認する','公園を歩いて編集に戻る') else
                   '見た目を整える / ゴール：色・ベンチ・空のある公園にする' if title=='葉の色を作る' or any(p['title']=='葉の色を作る' for p in pages) else
                   '形を作る / ゴール：床・歩道・木を置く' if number >= 7 else
                   '制作の準備 / ゴール：新しいワールドの編集画面を開く')
        text(fs,18,14,174,8,section,8,muted,lineHeight=1.2)
        rule(fs,18,24,174)
        text(fs,18,35,174,20,title,21,ink,True,lineHeight=1.25)
        text(fs,18,59,174,15,lead,10.5,lineHeight=1.5)
        for i,(heading,body,name,box) in enumerate(actions):
            y = 80 + i * 99
            # Visible order markers make the screenshot/description pairs easy to follow.
            text(fs,18,y,12,10,f'{i+1:02d}',11,blue,True,lineHeight=1.3)
            text(fs,33,y,159,10,heading,12,blue,True,lineHeight=1.3)
            panel(fs,18,y+13,102,77,'#f1f4f8',1)
            if name in ('guide-new-material-menu','guide-material-actions'):
                image(fs,crop(name,box),20,y+15,98,49)
                bar=(281,588,746,628) if name=='guide-new-material-menu' else (281,588,400,628)
                bar_source=name if name=='guide-new-material-menu' else 'guide-material-rename'
                image(fs,crop(bar_source,bar),20,y+67,98,20)
            else:
                image(fs,crop(name,box),20,y+15,98,73)
            text(fs,127,y+15,65,75,body,10.5,lineHeight=1.6)
        add(fs,title)

    inspector = (965,130,1263,414)
    material = (971,646,1264,785)
    modal = (330,49,952,814)
    scene = (281,123,961,586)
    fs=[]
    image(fs,'guide-park-thumbnail',18,118,174,130)
    panel(fs,18,24,174,85,'#ffffff')
    panel(fs,128,17,64,30,'#18243e')
    fs.append(dict(id='studio-cover-official-logo',type='vector',asset='xrift-official-logo',x=134,y=8,width=52,height=52,color='#ffffff'))
    image(fs,'guide-studio-icon',18,12,12,12)
    text(fs,22,30,166,10,'はじめてのXRift Studio',13,blue,True)
    text(fs,22,52,166,43,'小さな公園をつくって\n公開しよう',27,ink,False,lineHeight=1.5,fontFamily='Dela Gothic One')
    text(fs,22,98,166,10,'画面を見ながら、新しいワールドを作る。',11)
    text(fs,18,254,174,23,'英語の画面に慣れていなくても進められる、デスクトップ版の入門書です。形を置き、色をつけ、公園を歩いてから公開します。',10.5)
    add(fs,'小さな公園をつくって公開しよう')

    fs=[]
    text(fs,18,24,174,22,'今回作る公園',23,ink,True,fontFamily='Noto Serif JP')
    image(fs,'guide-park-thumbnail',18,61,174,123)
    text(fs,18,185,174,10,'まずは、小さな完成から。',13,muted,fontFamily='Yomogi',lineHeight=1.6)
    text(fs,18,199,174,13,'木とベンチがある、小さなワールド',13,blue,True)
    text(fs,18,221,174,42,'床と歩道、木を形から作り、色と空を整えます。開始位置を決めたら、Playで公園を歩いてください。最後に作品の情報と紹介画像を用意して公開します。',11)
    add(fs,'今回作る公園')
    contents_index=len(pages)
    add([],'制作の流れと目次')

    page('制作を始める準備', '本書はWindows版の画面で説明します。',[
        ('Studioを用意する','公式サイトの「Windows版を無料ダウンロード」から入手します。インストールの画面は、サイトの「インストール手順を見る」で確認できます。','guide-download',(636,157,1200,656)),
        ('Studioを起動する','起動するとプロジェクト一覧が開きます。プロジェクトは、制作中のワールドを保存する単位です。上部の「新規プロジェクト」から始めます。','guide-projects',(95,94,650,243))])
    page('新しいワールドを作る','今回は、何も置かれていないワールドから始めます。',[
        ('「ワールドをビジュアルで作る」を選ぶ','新規プロジェクトの画面で、左下のこの項目を選びます。形や色を画面で操作する作り方です。','guide-new-choice',(175,435,635,585)),
        ('「空のワールド」で作成する','名前にmy-first-parkと入力します。「空のワールド」を選び、画面右下の作成ボタンを押してください。','guide-create-name',(150,55,1133,806))])
    page('選ぶ場所と設定する場所','左で物を選び、右で位置や大きさを変えます。',[
        ('左の一覧から「床」を選ぶ','Hierarchyは、ワールドにある物の一覧です。「床」の行をクリックすると、右に床の設定が出ます。','guide-floor-size',(0,88,281,367)),
        ('右の入力欄を見る','Inspectorは、選んだ物の設定欄です。Transformの下に「位置」「回転」「大きさ」が並びます。数値をクリックして入力し、Enterで確定します。','guide-floor-size',inspector)])
    page('床を広げる','公園の地面になる床を、14メートル四方にします。',[
        ('「大きさ」のXとYを14にする','床を選んだまま、Xに14、Yに14を入力します。Zは1です。床は平面なので、この設定で横と奥行きが広がります。','guide-floor-size',inspector),
        ('広がった床を確認する','中央の画面で床が広がります。床の回転は最初からXが−90度です。回転の値はそのままで進めます。','guide-floor-size',scene)])
    page('歩道になる形を追加する','細長い立方体を、床の上に置きます。',[
        ('「素材を追加」を開く','画面上部の「素材を追加」を押し、「Entityを作成」を選びます。Entityは、ワールドに置く物を指します。','guide-create-entity',(855,31,1267,576)),
        ('「基本形状」からCubeを選ぶ','Cubeは立方体です。立方体を一つ追加すると、左の一覧と中央の画面に新しい物が現れます。','guide-primitives',(855,89,1150,560))])
    page('立方体を細長い歩道にする','右の設定欄で名前と数値を変えます。',[
        ('名前・位置・大きさを入力する','名前を「歩道」にします。\n位置はX=0、Y=0.015、Z=0。\n大きさはX=3、Y=0.03、Z=14です。回転はすべて0のままです。','guide-path-transform',inspector),
        ('床の中央に道ができる','幅3メートルの道が床の中央を通ります。Yを少し上げて、床の表面と道が重ならないようにしています。','guide-path-transform',scene)])
    page('円柱で木の幹を作る','歩道の左側に木を一本置きます。',[
        ('Cylinderを追加する','「素材を追加」→「Entityを作成」→「基本形状」と進みます。Cylinderは円柱です。円柱を選んで追加してください。','guide-primitives',(855,89,1150,560)),
        ('名前と数値を入力する','名前は「木の幹1」。\n位置はX=−3、Y=0.9、Z=−2。\n大きさはX=0.45、Y=1.8、Z=0.45です。','guide-trunk-transform',inspector)])
    page('球で木の葉を作る','幹の上に球を置き、木の形にします。',[
        ('Sphereを追加する','同じ「基本形状」のメニューでSphereを選びます。Sphereは球です。','guide-primitives',(855,89,1150,560)),
        ('幹の上に球を置く','名前は「木の葉1」。\n位置はX=−3、Y=2.2、Z=−2。\n大きさはX=2.3、Y=2.5、Z=2.3です。','guide-leaves-transform',inspector)])
    page('葉の色を作る','色を付けるための素材を、マテリアルと呼びます。',[
        ('下の素材欄で「新規マテリアル」','Assetsは素材の一覧です。見出しの横にある＋ボタンを押し、「新規マテリアル」を選びます。','guide-new-material-menu',(725,180,1018,322)),
        ('素材を選び、名前を変える','新しい素材を選び、「操作」から「名前を変更」を押します。次のページの手順で「葉の緑」と入力します。','guide-material-actions',(350,176,658,347))])
    page('素材名と緑の色を設定する','名前を付けておくと、後で色を選びやすくなります。',[
        ('名前を「葉の緑」にする','素材名の入力欄に「葉の緑」と入力し、Enterで確定します。右の設定欄を上にスクロールしてください。','guide-material-rename',(782,660,950,748)),
        ('Base Colorの色の四角を押す','Base Colorは表面の色です。「RGB」の右にある色の四角を押すと、色を選ぶ画面が開きます。','guide-leaf-color',(970,603,1264,738))])
    page('緑の色を葉に付ける','色を選んでから、木の葉に割り当てます。',[
        ('RGBの数値を入力する','色の画面でRに57、Gに123、Bに54を入力します。画面の外をクリックして閉じてください。','guide-green-picker',None),
        ('木の葉に「葉の緑」を選ぶ','左の「木の葉1」を選びます。右の「マテリアル」の選択欄を開き、「葉の緑」を選んでください。球が緑になります。','guide-material-dropdown',(970,632,1264,831))])
    page('床と歩道にも色を付ける','作り始めたときの素材を、そのまま色替えします。',[
        ('床の素材を緑にする','下のNeutral Groundを選びます。床が使っている素材です。Base Colorの画面でR=99、G=139、B=77を入力します。','guide-grass-material',material),
        ('歩道の素材を砂色にする','下の「ブルー」を選びます。歩道が使っている素材です。R=213、G=185、B=136にすると砂色になります。','guide-sand-material',material)])
    page('木の幹を茶色にする','葉と同じ手順で、茶色の素材を作ります。',[
        ('「木の茶色」を作る','下の＋から新規マテリアルを作成します。「操作」→「名前を変更」で「木の茶色」と名付け、R=129、G=83、B=46にします。','guide-brown-material',material),
        ('幹に茶色を付ける','「木の幹1」を選び、右のマテリアル欄で「木の茶色」を選びます。床、歩道、葉、幹にそれぞれ色が付きました。','guide-trunk-brown',(971,616,1264,702))])
    page('ベンチの座面を作る','三つの立方体で、座面と二本の脚を作ります。',[
        ('Cubeを追加して座面にする','「基本形状」からCubeを追加します。名前は「ベンチの座面」。\n位置はX=3、Y=0.6、Z=1。\n大きさはX=2、Y=0.2、Z=0.8です。','guide-bench-seat',inspector),
        ('座面に茶色を付ける','右のマテリアル欄で「木の茶色」を選びます。歩道の右側に、茶色の板ができます。','guide-bench-seat',(966,650,1264,740))])
    page('ベンチに二本の脚を付ける','脚もCubeを追加して作ります。',[
        ('一本目の脚を置く','名前は「ベンチの脚1」。\n位置はX=2.3、Y=0.25、Z=1。\n大きさはX=0.2、Y=0.5、Z=0.65。素材は「木の茶色」です。','guide-bench-leg1',inspector),
        ('二本目の脚を置く','もう一つCubeを追加します。名前は「ベンチの脚2」。Xの位置を3.7にし、ほかの値と素材は一本目の脚と同じにします。','guide-bench-leg2',inspector)])
    page('空を表示する','黒い背景を、青空の背景に変えます。',[
        ('左下の歯車からシーン設定を開く','左下の歯車を押すと、右にシーン設定が出ます。下にスクロールしてSkyboxの項目を探してください。Skyboxは背景の空です。','guide-scene-settings',(0,586,460,832)),
        ('Skyboxの「背景に表示」を入れる','「背景に表示」にチェックを入れてください。空の色は最初の設定のままで、中央の画面に明るい空が表示されます。','guide-sky-enabled',(971,386,1265,609))])
    page('影になった部分を明るくする','木の裏側も見えるよう、全体を照らす光を加えます。',[
        ('Ambient Lightの項目を探す','シーン設定をさらに下にスクロールします。Ambient Lightは環境光です。','guide-ambient-toggle',(972,170,1265,333)),
        ('「Ambient Lightを有効にする」を入れる','チェックを入れます。色は白、強さは0.55のままです。木の暗かった部分が少し明るくなります。','guide-ambient-enabled',(972,170,1265,333))])
    page('人が最初に立つ場所を決める','Spawn Pointは、ワールドに入った人の開始位置です。',[
        ('左のSpawn Pointを選ぶ','左の一覧でSpawn Pointの行をクリックします。床や木と同じように、右の「位置」で場所を決められます。','guide-spawn-select',(0,210,281,368)),
        ('歩道の手前に開始位置を置く','位置をX=0、Y=0.05、Z=5にします。回転はすべて0です。人が入ると、道の先を向いて立ちます。','guide-spawn-position',inspector)])
    page('床に立てることを確認する','作成時から付いている床の設定を確認して、Playを始めます。',[
        ('床のBox Colliderを見る','左で「床」を選び、右を下にスクロールします。Box Colliderはぶつかる形の設定です。「有効」にチェックが入り、Rigid BodyがFixed（固定）なら、そのまま進めます。','guide-floor-collider',(970,463,1265,605)),
        ('Playを押す','中央上のPlayは動作確認です。押すと、人が入ったときと同じ高さで公園を見られます。準備中の表示が消えるまで待ってください。','guide-play-ready',(281,87,962,586))])
    page('公園を歩いて編集に戻る','落下せずに道を歩けるか、景色と一緒に確かめます。',[
        ('画面をクリックして歩く','中央をクリックするとマウスで向きを変えられます。Wで前、Sで後ろ、Aで左、Dで右へ進みます。木やベンチの近くを歩いてみてください。','guide-play-move',(281,87,962,586)),
        ('Escを押してからStopを押す','Escでマウス操作を解除します。中央上のStopは動作確認の終了です。Stopを押すと編集画面に戻ります。','guide-play-release',(281,87,962,586))])
    page('公開する作品の情報を書く','「XRiftへ公開」から、公開前の確認画面を開きます。',[
        ('右上の「XRiftへ公開」を押す','画面上部の「保存済み」を確認してから、右上の「XRiftへ公開」を押します。','guide-play-stop',(663,31,1273,86)),
        ('タイトルと説明を入力する','タイトルを「はじめての公園」にします。説明には、木とベンチがある小さな公園で、道を歩いて景色を楽しめることを書きます。','guide-publish-information',(352,208,913,420))])
    page('公開用の画像を作る','サムネイルは、ワールドの紹介に使う小さな画像です。',[
        ('「現在のワールドから作成」を押す','公開画面のサムネイル欄にあるボタンを押します。Studioが現在のワールドから紹介画像を作ります。','guide-publish-information',(352,435,913,653)),
        ('作成された画像を確認する','木・歩道・ベンチが写っているか見ます。画像を作り直す場合も、同じ「現在のワールドから作成」を押します。','guide-thumbnail-ready',(352,435,913,653))])
    page('公開前の確認を済ませる','公開画面を下にスクロールして、確認結果を見ます。',[
        ('アカウントと公開チェックを確認する','XRiftアカウントに自分の名前が出ているか確認します。未ログインの場合は表示されたログインから進めます。「公開チェック」に問題が出たら、指摘された設定を直してください。','guide-publish-check',(352,349,913,681)),
        ('「XRiftへ公開」で送信する','画面下部の「公開前の確認が完了しました」を確認し、「XRiftへ公開」を押します。送信中は処理が終わるまで待ちます。','guide-thumbnail-ready',(350,739,934,809))])

    fs=[]
    text(fs,18,24,174,22,'制作の流れと目次',23,ink,True)
    sections=[('制作の準備','新しいワールドを開く','制作を始める準備'),
              ('形を作る','床・歩道・木を置く','床を広げる'),
              ('見た目を整える','色・ベンチ・空のある公園にする','葉の色を作る'),
              ('動作確認','公園に立ち、道を歩けるようにする','人が最初に立つ場所を決める'),
              ('公開の準備','作品の情報と紹介画像を整える','公開する作品の情報を書く')]
    for i,(heading,goal,start) in enumerate(sections):
        y=64+i*43
        target=next(j+1 for j,p in enumerate(pages) if p['title']==start)
        text(fs,18,y,148,12,heading,14,blue,True)
        text(fs,178,y,14,12,str(target),12,blue,True,align='right')
        text(fs,18,y+17,174,17,'ゴール：'+goal,11)
    pages[contents_index]['frames']=fs
    (root / 'resources/technical-book/guide-crops.json').write_text(json.dumps(crops,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return len(pages)
