#!/usr/bin/env python3
"""Build the pages of 「はじめてのXRift Studio」 from one capture run.

    python3 scripts/make-studio-pages.py <output of capture-studio-screens.mjs>
    python3 scripts/make-tech-book.py

The capture run holds full-window PNGs and, for each one, the pixel rectangles of
what the step points at. This script cuts the crops, lays out the four-step pages
(millimetres on A4) with red outlines placed from those rectangles, and rewrites the
cover, contents, chapters, lesson mapping and the capture record. Needs Pillow.
"""
import sys, json, hashlib, pathlib
from PIL import Image

HON = pathlib.Path(__file__).resolve().parents[1]
BOOK = HON/'resources/technical-book'
OUT_DIRS = [BOOK/'assets/live', HON/'examples/assets/live']


SANS = 'Noto Sans JP'; INK = '#171c24'; PURPLE = '#7944c5'; RED = '#d92d20'
COLS = {0: 18, 1: 109}; COLW = 83
ROWS = {0: dict(head=67, img=78, end=169), 1: dict(head=174, img=185, end=270)}

def T(id, x, y, w, h, text, size, lh=1.45, color=INK, bold=False, **kw):
    f = dict(id=id, type='text', x=round(x, 3), y=round(y, 3), width=round(w, 3), height=round(h, 3), text=text,
             fontFamily=SANS, fontSize=size, lineHeight=lh, color=color, bold=bold)
    f.update(kw); return f

def chrome(key, chapter, title, video=None, toc=True):
    p = f'four-{key}'
    fs = [T(f'{p}-paper', 0, 0, 210, 297, '', 4, background='#fffdf8'),
          T(f'{p}-chapter', 18, 10, 174, 8, chapter, 8.5, bold=True),
          dict(id=f'{p}-top-rule', type='vector', asset='editorial-rule', x=18, y=19, width=174, height=5, color='#d0c5d8'),
          T(f'{p}-title', 18, 27, 174, 17, title, 20.5, lh=1.25, bold=True),
          dict(id=f'{p}-bottom-rule', type='vector', asset='editorial-rule', x=18, y=278, width=174, height=5, color='#d0c5d8'),
          T(f'{p}-page', 177, 285, 15, 8, '{page}', 8.5, color=PURPLE, align='right')]
    if toc: fs.append(T(f'{p}-toc', 18, 285, 50, 7, '目次へ戻る', 8, color=PURPLE, link={'pageKey': 'toc-1'}))
    if video: fs.append(T(f'{p}-video', 76, 285, 94, 7, '動画で確認する', 8, color=PURPLE, align='center', link={'uri': video}))
    return fs

def goal_check(key, goal, check):
    b = f'beginner-{key}'
    return [T(f'{b}-goal-bg', 18, 46.5, 174, 14.5, '', 4, lh=1.4, background='#f5f1fa', borderRadius=2),
            T(f'{b}-goal-label', 21, 49, 31, 8, 'このページの目標', 8.7, lh=1.4, color='#72519a', bold=True),
            T(f'{b}-goal', 54, 48.3, 135, 12, goal, 10.2, lh=1.4),
            T(f'{b}-check', 18, 272, 174, 6, '確認：' + check, 9, lh=1.4, color='#625d68')]


def callout(id, x, y, w, h):
    """Red outline; hon needs frames of at least 5 mm, so small targets get a 5 mm box around their centre."""
    if w < 5.2: x -= (5.2 - w) / 2; w = 5.2
    if h < 5.2: y -= (5.2 - h) / 2; h = 5.2
    return T(id, x, y, w, h, '', 4, color=RED, borderColor=RED, borderWidth=0.45, borderRadius=0.6)

def place(fs, key, n, col, row, heading, body, images, counter, link=None):
    """images: list of rows; a row is one image spec or a list of specs laid out left to right.
    spec: dict(src, box=(x,y,w,h) crop in capture px, w=mm width, targets=[(x,y,w,h) capture px], pad=px)."""
    p = f'four-{key}-step-{n}'; x0 = COLS[col]; r = ROWS[row]
    fs.append(T(f'{p}-number', x0, r['head'], 8, 10, str(n), 11.5, color=PURPLE, bold=True))
    fs.append(T(f'{p}-heading', x0 + 11, r['head'], 72, 8, heading, 12, lh=1.3, bold=True))
    y = r['img']; i = 0
    for line in images:
        line = line if isinstance(line, list) else [line]
        x = x0; tall = 0
        for im in line:
            bx, by, bw, bh = im['box']
            w = min(im.get('w', COLW), COLW); h = w * bh / bw
            fs.append(dict(id=f'{p}-image-{i}', type='image', source=im['src'], x=round(x, 3), y=round(y, 3), width=round(w, 3), height=round(h, 3), fit='contain', borderRadius=1))
            fs.append(T(f'{p}-frame-{i}', x, y, w, h, '', 4, color='#c9c3d2', borderColor='#c9c3d2', borderWidth=0.2, borderRadius=1))
            i += 1; s = w / bw; pad = im.get('pad', 6)
            for tx, ty, tw, th in im.get('targets', []):
                counter[0] += 1
                cx0 = max(bx, tx - pad); cy0 = max(by, ty - pad); cx1 = min(bx + bw, tx + tw + pad); cy1 = min(by + bh, ty + th + pad)
                fs.append(callout(f'guide-callout-{key}-{counter[0]:03d}', x + (cx0 - bx) * s, y + (cy0 - by) * s, (cx1 - cx0) * s, (cy1 - cy0) * s))
            x += w + 2.5; tall = max(tall, h)
        y += tall + 2.5
    by = y + 0.5
    fs.append(T(f'{p}-body', x0, by, COLW, r['end'] - by, body, 10.5, **({'link': link} if link else {})))
    lines = sum(-(-max(1, len(l)) // 22) for l in body.split('\n'))
    return round(r['end'] - by - lines * 10.5 * 0.3528 * 1.45, 1)

def four_step_page(key, chapter_id, chapter, title, goal, check, steps, video=None):
    fs = chrome(key, chapter, title, video); counter = [0]; room = []
    for n, s in enumerate(steps, 1):
        col, row = (n - 1) % 2, (n - 1) // 2
        room.append(place(fs, key, n, col, row, s['heading'], s['body'], s['images'], counter, s.get('link')))
    fs += goal_check(key, goal, check)
    return dict(id=key, key=key, title=title, chapterId=chapter_id, frames=fs), room


class Run:
    """One capture run: full-window PNGs plus the pixel rectangles of what each step points at."""
    def __init__(self, root):
        self.root = pathlib.Path(root)
        self.manifest = json.loads((self.root/'capture-manifest.json').read_text())
        self.by = {f"{c['group']}/{c['name']}": c for c in self.manifest['captures']}
        self.crops = {}
        web = self.root/'xrift-login/rects.json'   # from capture-xrift-login.mjs
        if web.exists():
            w = json.loads(web.read_text())
            for name in ('login', 'register'):
                self.by[f'xrift-login/{name}'] = dict(file=f'xrift-login/{name}.png', step='p13', targets=w[name], pixels=w['pixels'])

    def cap(self, ref): return self.by[ref]

    def rect(self, ref, label):
        r = self.cap(ref)['targets'].get(label)
        if r is None: raise KeyError(f'{ref}: no target {label!r}; have {list(self.cap(ref)["targets"])}')
        return r

    def around(self, ref, labels, pad=(12, 12, 12, 12), ratio=None, extra=()):
        """Crop box around the named targets (+ extra pixel rects), padded; `ratio` = minimum width/height."""
        rs = [self.rect(ref, l) for l in labels] + [list(e) for e in extra]
        x0 = min(r[0] for r in rs) - pad[0]; y0 = min(r[1] for r in rs) - pad[1]
        x1 = max(r[0] + r[2] for r in rs) + pad[2]; y1 = max(r[1] + r[3] for r in rs) + pad[3]
        W, H = self.cap(ref)['pixels']
        x0, y0, x1, y1 = max(0, x0), max(0, y0), min(W, x1), min(H, y1)
        return [x0, y0, x1 - x0, y1 - y0]

    def cut(self, name, ref, box):
        """Write the crop to both asset folders and return (source, box)."""
        x, y, w, h = [int(round(v)) for v in box]
        im = Image.open(self.root/self.cap(ref)['file']).convert('RGB').crop((x, y, x + w, y + h))
        for d in OUT_DIRS:
            d.mkdir(parents=True, exist_ok=True); im.save(d/f'{name}.png', optimize=True)
        self.crops[name] = dict(capture=self.cap(ref)['file'], step=self.cap(ref)['step'], box=[x, y, w, h])
        return f'assets/live/{name}.png', (x, y, w, h)

    def img(self, name, ref, box, targets=(), **kw):
        """Image spec for pagegen.place. targets: target labels or pixel rects to outline in red."""
        src, b = self.cut(name, ref, box)
        ts = [tuple(self.rect(ref, t)) if isinstance(t, str) else tuple(t) for t in targets]
        self.crops[name]['targets'] = [list(t) for t in ts]
        return dict(src=src, box=b, targets=ts, **kw)



CH = {'01': '01  はじめる準備', '02': '02  形と空をつくる', '03': '03  色と絵をつける', '04': '04  モデルを置く', '05': '05  アップロードする'}
GUIDE = 'https://webxr-jp.github.io/xrift-studio/guide/'
INSPECTOR = (1920, 84, 480)  # x, y, width of the Inspector in capture px
HIER = (0, 84, 278)


def step(heading, body, *images, **kw): return dict(heading=heading, body=body, images=list(images), **kw)


def scene(R, name, ref, cx, cy, w=1000, h=420, targets=(), mm=83, **kw):
    """A crop of the 3D view centred on (cx, cy)."""
    x = min(max(278, cx - w / 2), 1920 - w); y = min(max(138, cy - h / 2), 1258 - h)
    return R.img(name, ref, (x, y, w, h), targets, w=mm, **kw)


def hier(R, name, ref, labels, y=235, h=180, w=36.5): return R.img(name, ref, (0, y, 278, h), labels, w=w, pad=0)


def new_project(R):
    s = [
        step('エディターを開く', '下のURLをブラウザーで開き、「新規プロジェクト」を押します。\nhttps://webxr-jp.github.io/xrift-studio/editor.html',
             R.img('p4-library', 'new-project/project-library', (370, 95, 1000, 300), ['新規プロジェクト']),
             link={'uri': 'https://webxr-jp.github.io/xrift-studio/editor.html'}),
        step('ワールドを選ぶ', '「ワールドを作る」を押します。ワールドは、人が集まって歩ける空間のことです。',
             R.img('p4-choice', 'new-project/create-choice', (806, 561, 788, 529), ['ワールドを作る'], w=70)),
        step('名前をつけて作る', 'プロジェクト名を my-first-world にして、「作成して開く」を押します。',
             R.img('p4-name', 'new-project/create-name', (806, 619, 788, 413), ['プロジェクト名', '作成して開く'], w=70)),
        step('画面が開いたことを確かめる', '編集画面が開きます。左の一覧に、床のPlane、箱のBox、光のLight、開始位置のSpawnPointが最初から入っています。上部に「ブラウザに保存済み」と出ていれば、作業は自動で保存されています。',
             [R.img('p4-entities', 'editor-layout/editor-baseline', (0, 84, 278, 330), [(0, 256, 277, 144)], w=30, pad=0),
              R.img('p4-saved', 'new-project/editor-opened', (1290, 0, 440, 84), ['ブラウザに保存済み'], w=50.5)]),
    ]
    return four_step_page('new-project', '01', CH['01'], '新しいワールドを作る', '新しいワールドを作り、編集画面を開く。',
                            '左の一覧に4つの名前があり、上部に「ブラウザに保存済み」と出ている。', s, GUIDE + 'lesson-01-01.html')


def transform_basics(R):
    insp = lambda name, ref, labels, y=290, h=200: R.img(name, ref, (1930, y, 460, h), labels, w=44)
    s = [
        step('箱を選んで、矢印で動かす', '左のHierarchyで「Box」を押すと、箱に3色の矢印が出ます。赤い矢印をドラッグすると、箱が横に動きます。右の「位置」のXも一緒に変わります。',
             [hier(R, 'p6-box-row', 'transform-basics/box-gizmo', ['Boxの行']), insp('p6-dragged', 'transform-basics/box-dragged', ['位置X'])],
             scene(R, 'p6-gizmo', 'transform-basics/box-dragged', 1170, 750, 1000, 380, [(1235, 770, 60, 36)], pad=10)),
        step('数値で位置と大きさを決める', '「位置」を -2.5 / 0.5 / -3、「大きさ」を 1.4 / 1 / 0.6 にします。左からX（横）・Y（高さ）・Z（奥行き）で、1が約1mです。箱が横長の台になります。',
             [insp('p6-numbers', 'transform-basics/box-transform', ['位置', '大きさ']),
              scene(R, 'p6-numbers-scene', 'transform-basics/box-transform', 1133, 575, 500, 270, mm=36.5)]),
        step('回して、元に戻す', '「回転」のYを45にすると、台が斜めを向きます。次に上部の「元に戻す」（左向きの矢印）を押すと、0に戻ります。失敗しても戻せるので、気軽に試せます。',
             [insp('p6-rotate', 'transform-basics/box-rotated', ['回転Y']),
              scene(R, 'p6-rotate-scene', 'transform-basics/box-rotated', 1133, 575, 500, 270, mm=36.5)],
             R.img('p6-undo', 'transform-basics/box-undo', (1100, 0, 520, 84), ['元に戻す'], w=52)),
        step('床を広げる', 'Hierarchyで「Plane」（床）を押し、「大きさ」を 20 / 20 / 1 にします。歩き回れる広さになります。「回転」の -90 は床を寝かせるための値なので、変えません。',
             [hier(R, 'p6-plane-row', 'transform-basics/floor-wide', ['Planeの行']), insp('p6-floor', 'transform-basics/floor-wide', ['大きさ'])],
             scene(R, 'p6-floor-scene', 'transform-basics/floor-wide', 1000, 760, 1300, 400)),
    ]
    return four_step_page('transform-basics', '02', CH['02'], '箱を動かして台にする', '箱の位置と大きさを変えて台にし、床を広げる。',
                            '広い床の上に、横長の台がある。', s, GUIDE + 'lesson-01-02.html')


def editor_layout(R):
    key = 'editor-layout'; fs = chrome(key, CH['01'], '画面の4つの領域', GUIDE + 'lesson-01-03.html')
    src, box = R.cut('p5-regions', 'editor-layout/editor-baseline', (0, 0, 2400, 1588))
    y0 = 76; s = 174 / 2400; h = 1588 * s
    fs.append(T('beginner-editor-layout-controls', 18, 62.5, 174, 12, '視点は、シーンの上で左ドラッグすると回り、右ドラッグで横に動き、ホイールで近づきます。数値を入力したらEnterで確定します。', 9.2, lh=1.4))
    fs.append(dict(id='diagram-image', type='image', source=src, x=18, y=y0, width=174, height=round(h, 3), fit='contain'))
    rows = [('Hierarchy', 'Hierarchy\nヒエラルキー', '置いてあるものの一覧です。名前を押すと、そのものを選べます。'),
            ('シーン', 'シーン', '作っている空間が見えます。ここで形や位置を確かめます。'),
            ('Inspector', 'Inspector\nインスペクター', '選んだものの設定です。位置や大きさ、色をここで変えます。'),
            ('Assets', 'Assets\nアセット', '色の設定や画像など、作品で使う素材の置き場です。')]
    for i, (label, name, role) in enumerate(rows):
        x, y, w, hh = R.rect('editor-layout/editor-baseline', label)
        hh = min(hh, 1588 - y)
        fs.append(T(f'guide-callout-{key}-{i + 1:03d}', 18 + x * s + 0.3, y0 + y * s + 0.3, w * s - 0.6, hh * s - 0.6, '', 4, color=RED, borderColor=RED, borderWidth=0.45))
        bx = 18 + (x + w / 2) * s - 3.5; by = y0 + (y + hh / 2) * s - 3.5
        if label == 'シーン': by -= 22
        fs.append(T(f'diagram-badge-{i + 1}', bx, by, 7, 7, '', 4, lh=1.8, background=PURPLE, borderRadius=2))
        fs.append(T(f'diagram-number-{i + 1}', bx, by, 7, 7, str(i + 1), 9, lh=1.8, color='#fff', bold=True, align='center'))
    ty = 195
    fs.append(T('layout-table-background', 18, ty, 174, 74, '', 4, lh=1.35, background='#ffffff', borderRadius=3, borderColor='#ded8e8', borderWidth=0.2))
    fs.append(T('layout-table-head-bg', 18, ty, 174, 10, '', 4, lh=1.35, background='#f7f4ff', borderRadius=2))
    for x, w, label in [(21, 9, '番号'), (35, 35, '名前'), (76, 112, '役割')]:
        fs.append(T(f'layout-table-head-{x}', x, ty + 1.5, w, 8, label, 9, lh=1.35, bold=True))
    for i, (label, name, role) in enumerate(rows):
        ry = ty + 12.5 + i * 15.5
        if i: fs.append(dict(id=f'layout-table-rule-{i}', type='vector', asset='editorial-rule', x=18, y=ry - 4.2, width=174, height=5, color='#ded8e8'))
        fs.append(T(f'layout-table-num-{i}', 21, ry, 9, 10, str(i + 1), 9.3, lh=1.35, color=PURPLE, bold=True))
        fs.append(T(f'layout-table-name-{i}', 35, ry, 38, 12, name, 9.6, lh=1.3, bold=True))
        fs.append(T(f'layout-table-role-{i}', 76, ry, 112, 12, role, 9.6, lh=1.4))
    fs += goal_check(key, '4つの領域の名前と役割を知り、箱を選んで設定を表示する。', 'Hierarchyで「Box」を押すと、Inspectorに位置・回転・大きさが出る。')
    return dict(id=key, key=key, title='画面の4つの領域', chapterId='01', frames=fs), []


def insp(R, name, ref, labels, y=290, h=200, w=44, **kw): return R.img(name, ref, (1930, y, 460, h), labels, w=w, **kw)


PLAZA_BOX = (190, 500, 1800, 990)          # beauty/landscape-front → the picture on p3
COVER_REF = 'beauty/portrait-plaza'; COVER_CROP = (70, 138, 1579, 2272); COVER_INK = '#171c24'
STORE_CATEGORY = (214, 845, 306, 133)      # 「透過画像」/「3Dセット」 in the store's left column


def sky_light(R):
    rot = ' / '.join(str(v) for v in R.manifest['book']['light']['rotation'])
    s = [
        step('ストアで空の一覧を開く', '上部の「素材を追加」を押し、「アセットストア」を選びます。アセットストアは、空やモデルなどの素材を追加できる場所です。左の「Skybox Shader」を押すと、空の一覧が出ます。',
             [R.img('p7-add-menu', 'sky-light/add-menu', (1520, 0, 460, 330), ['素材を追加', 'アセットストア'], w=42),
              R.img('p7-category', 'sky-light/sky-store', (214, 1085, 306, 135), ['SkyboxShader'], w=38.5, pad=0)]),
        step('空を選んで設定する', '一覧の上にある「一日の空・7つの時間帯」を押し、「昼の青空」を選びます。右の詳細欄を下へスクロールして「Skyboxに設定」を押し、右上の×でストアを閉じます。',
             R.img('p7-sky-list', 'sky-light/sky-apply', (524, 464, 1140, 406), [tuple(R.rect('sky-light/sky-store', '一日の空7つの時間帯')), '昼の青空'], pad=0),
             [R.img('p7-sky-apply', 'sky-light/sky-apply', (1664, 1150, 525, 245), ['Skyboxに設定'], w=50),
              R.img('p7-close', 'sky-light/sky-apply', (2040, 258, 150, 84), ['閉じる'], w=24, pad=2)]),
        step('光の向きを変える', f'このままでは、箱の手前が暗く見えます（左の図）。Hierarchyで「Light」を押し、「回転」を {rot} にします。手前から光が当たり、箱が明るくなります（右の図）。',
             [scene(R, 'p7-light-before', 'sky-light/light-before', 712, 745, 520, 320, mm=40.25),
              scene(R, 'p7-light-after', 'sky-light/light-after', 712, 745, 520, 320, mm=40.25)],
             [hier(R, 'p7-light-row', 'sky-light/light-before', ['Lightの行']), insp(R, 'p7-light-rotation', 'sky-light/light-after', ['回転'])]),
        step('空と光を確かめる', '黒かった背景が青空になり、箱と床が明るく見えます。Skybox（スカイボックス）は、空間を包む空のことです。ほかの空も、同じ手順で試せます。',
             R.img('p7-sky-result', 'sky-light/light-after', (278, 300, 1642, 800), [])),
    ]
    return four_step_page('sky-light', '02', CH['02'], '空と光をつける', '空を設定し、光の向きを変えて、明るい場所にする。',
                            '背景が青空になり、箱の手前が明るく見える。', s, GUIDE + 'lesson-01-07.html')


def collider_spawn(R):
    s = [
        step('床に立てることを確かめる', 'Hierarchyで「Plane」を押し、Inspectorの「Collision」が Box Collider になっていることを見ます。Collider（コライダー）は当たり判定です。これがないと、床をすり抜けて落ちます。',
             insp(R, 'p8-collision', 'collider-spawn/floor-collision', ['Collision'], 500, 220, w=62)),
        step('開始位置を決める', 'Hierarchyで「SpawnPoint」（スポーンポイント）を押します。入った人が最初に立つ場所です。「位置」を 0 / 0.1 / 4 にすると、台から少し離れた手前に立つことになります。',
             [hier(R, 'p8-spawn-row', 'collider-spawn/spawn-transform', ['SpawnPointの行']), insp(R, 'p8-spawn', 'collider-spawn/spawn-transform', ['位置'])]),
        step('Playで歩く', 'シーンの上の「Play」を押し、画面をクリックして操作を始めます。W（前）・S（後ろ）・A（左）・D（右）のキーで歩き、マウスで見回します。台の近くまで歩いてみましょう。',
             R.img('p8-play-button', 'collider-spawn/back-to-edit', (278, 84, 760, 54), ['Play'], pad=2),
             R.img('p8-play', 'collider-spawn/play-start', (278, 138, 1642, 780), [])),
        step('Stopで編集に戻る', 'Escキーを押してマウスを自由にし、「Stop」を押します。編集画面に戻ります。この先も、何かを置いたらPlayで歩いて確かめます。',
             R.img('p8-stop-button', 'collider-spawn/play-walk', (278, 84, 760, 54), ['Stop'], pad=2),
             R.img('p8-walk', 'collider-spawn/play-walk', (278, 138, 1642, 780), [])),
    ]
    return four_step_page('collider-spawn', '02', CH['02'], '歩いて確かめる', '開始位置を決め、Playで自分の作った場所を歩く。',
                            'Playで床に立ち、台の近くまで歩ける。', s, GUIDE + 'lesson-01-05.html')


def material_color(R):
    color = lambda name, ref: R.img(name, ref, (1930, 930, 460, 220), ['色の欄'], w=44)
    s = [
        step('箱の色の設定を開く', '色や質感の設定を「マテリアル」と呼びます。Hierarchyで「Box」を押し、Inspectorの下のほうにある「マテリアル」欄の右の、パレットの形のボタンを押します。箱のマテリアル「Box Material」の設定が開きます。',
             [hier(R, 'p9-box-row', 'material-color/box-material-field', ['Boxの行'], w=30),
              insp(R, 'p9-open', 'material-color/box-material-field', ['マテリアルを開くボタン'], 905, 150, w=50.5)]),
        step('色を選ぶ', '「Base Color」（基本色）の「RGB」の右にある色の箱を押すと、色を選ぶ画面が開きます。茶色を選ぶと、箱の色が変わります。本書の色は #c9a27a です。#で始まる英数字は色の番号で、色を選ぶ画面に番号の欄があれば、半角で入力できます。',
             [color('p9-box-color', 'material-color/box-color'), scene(R, 'p9-box-scene', 'material-color/box-color', 712, 745, 500, 288, mm=36.5)]),
        step('床の色も同じ手順で変える', '「Plane」を押し、同じボタンで「Plane Material」を開きます。色の箱を押して緑を選ぶと、床が芝生のようになります。本書の色は #8fb573 です。',
             [hier(R, 'p9-plane-row', 'material-color/floor-material-field', ['Planeの行']), color('p9-floor-color', 'material-color/floor-color')]),
        step('色を確かめる', '緑の床の上に、茶色の台が見えます。同じ手順で、好きな色に変えてもかまいません。Inspectorの左上の「Planeへ戻る」を押すと、床の設定に戻ります。',
             R.img('p9-result', 'material-color/colors-scene', (278, 300, 1642, 800), [])),
    ]
    return four_step_page('material-color', '03', CH['03'], '色を変える', '箱と床の色を変える。',
                            '台が茶色、床が緑色になっている。', s, GUIDE + 'lesson-02-03.html')


def sign(R):
    s = [
        step('絵を追加する', 'アセットストアを開き、「透過画像」で「うさぎ」を選んで、右下の「プロジェクトに追加」を押します。右上の×でストアを閉じます。',
             [R.img('p10-category', 'sign/rabbit-store', STORE_CATEGORY, ['透過画像'], w=34, pad=0),
              R.img('p10-card', 'sign/rabbit-store', (530, 488, 240, 320), ['うさぎのカード'], w=22, pad=0)],
             R.img('p10-add', 'sign/rabbit-store', (1694, 1285, 495, 110), ['プロジェクトに追加'], w=48.5)),
        step('板を追加する', '「素材を追加」→「Entityを作成」→「基本形状」→「Plane」を選びます。Entity（エンティティ）は、シーンに置くもののことです。灰色の板が床に寝た状態で増えるので、Inspectorのいちばん上の欄で名前を「看板」に変えます。',
             [R.img('p10-plane-menu', 'sign/plane-menu', (1520, 0, 460, 310), ['素材を追加', 'Entityを作成', '基本形状', 'Plane'], w=42, pad=2),
              R.img('p10-name', 'sign/sign-transform', (1930, 150, 460, 90), ['Entity名'], w=38.5)]),
        step('板を台の上に立てる', '「位置」を -2.5 / 1.7 / -3、「回転」を 0 / 0 / 0、「大きさ」を 1.4 / 1.4 / 1 にします。回転を0にすると板が立ち、台の真上に乗ります。',
             [insp(R, 'p10-numbers', 'sign/sign-transform', ['位置', '回転', '大きさ']),
              scene(R, 'p10-board', 'sign/sign-transform', 712, 650, 420, 400, mm=36.5)]),
        step('絵を貼る', '「看板」のInspectorで「マテリアル」欄を押し、「うさぎ」を選びます。絵の背景は透明なので、うさぎだけが台の上に立って見えます。',
             [insp(R, 'p10-material', 'sign/sign-material', ['マテリアル欄'], 905, 150),
              scene(R, 'p10-result', 'sign/sign-material', 712, 650, 420, 400, mm=36.5)]),
    ]
    return four_step_page('sign', '03', CH['03'], '絵の看板を立てる', 'ストアの絵を板に貼り、台の上に看板を立てる。',
                            '台の上に、うさぎの絵が立っている。', s, GUIDE + 'lesson-02-04.html')


def import_assets(R):
    s = [
        step('ベンチを追加する', 'アセットストアの「3Dセット」を開き、検索欄に「ベンチ」と入れます。「ベンチ」を選んで「ベンチをシーンへ追加」を押すと、ストアが閉じてベンチが置かれます。',
             [R.img('p11-category', 'import-assets/bench-store', STORE_CATEGORY, ['3Dセット'], w=32, pad=0),
              R.img('p11-bench-search', 'import-assets/bench-store', (530, 432, 500, 82), ['検索欄'], w=48.5, pad=0)],
             [R.img('p11-bench-card', 'import-assets/bench-store', (530, 560, 252, 380), ['ベンチのカード'], w=22, pad=0),
              R.img('p11-bench-add', 'import-assets/bench-store', (1540, 1225, 640, 100), ['ベンチをシーンへ追加'], w=58.5)]),
        step('木を追加する', 'もう一度ストアの「3Dセット」を開き、「木」で検索します。似た素材も並ぶので、「木」という名前のカードを選び、「木をシーンへ追加」を押します。',
             [R.img('p11-tree-card', 'import-assets/tree-store', (530, 430, 500, 510), ['木のカード'], w=38, pad=0),
              R.img('p11-tree-add', 'import-assets/tree-store', (1540, 1225, 640, 100), ['木をシーンへ追加'], w=42.5)]),
        step('位置を決める', '全体を動かすので、少し右にずれた下の行（ベンチ本体、本体）ではなく、上の行を選びます。Hierarchyで「ベンチ」を押して「位置」を 0 / 0 / -7 に、「木」を押して -2.5 / 0 / -9 にします。',
             [hier(R, 'p11-rows', 'import-assets/tree-transform', ['親木の行'], 420, 170), insp(R, 'p11-tree-position', 'import-assets/tree-transform', ['位置'])],
             scene(R, 'p11-placed', 'import-assets/tree-transform', 1090, 600, 900, 300)),
        step('木を複製して並べる', 'Hierarchyの「木」を右クリックして「複製」を選びます。同じ場所に木がもう1本増え、選ばれた状態になります。そのまま「位置」を 2.5 / 0 / -9 にすると、ベンチの奥の左右に木が並びます。',
             [R.img('p11-duplicate', 'import-assets/tree-duplicate-menu', (0, 500, 510, 240), ['複製'], w=44, pad=0),
              scene(R, 'p11-result', 'import-assets/trees-placed', 1230, 590, 730, 414, mm=36.5)]),
    ]
    return four_step_page('import-assets', '04', CH['04'], 'ベンチと木を置く', 'ストアのモデルを追加し、位置を決めて並べる。',
                            'ベンチの奥の左右に、木が1本ずつある。', s, GUIDE + 'lesson-01-04.html')


def finish_check(R):
    s = [
        step('Playで全体を見る', '「Play」を押して、開始位置から広場を見ます。看板、ベンチ、2本の木が見えれば完成です。',
             R.img('p12-play', 'finish-check/play-result', (278, 138, 1642, 900), [])),
        step('歩いて見回す', '画面をクリックして歩き、看板やベンチに近づいてみます。位置や大きさが気になったら、Stopで戻って数値を直します。',
             R.img('p12-look', 'finish-check/play-look-left', (278, 138, 1642, 900), [])),
        step('保存されていることを確かめる', 'Escキーを押してから「Stop」を押し、編集に戻ります。上部に「ブラウザに保存済み」と出ていれば、次に同じブラウザーで開いたとき、プロジェクトの一覧から続きを始められます。',
             R.img('p12-saved', 'finish-check/export-button', (1290, 0, 940, 84), ['ブラウザに保存済み'], pad=3)),
        step('ファイルにも保存する', '「プロジェクトを書き出す」→「ダウンロード」で、作品をファイルに保存します。ブラウザーのデータが消えても、「プロジェクトを開く」からこのファイルを選べば元に戻せます。',
             R.img('p12-export-button', 'finish-check/export-button', (1620, 0, 610, 84), ['プロジェクトを書き出す'], w=62, pad=3),
             R.img('p12-export', 'finish-check/export-dialog', (806, 566, 788, 518), ['ダウンロード'], w=62)),
    ]
    return four_step_page('finish-check', '04', CH['04'], '全体を歩いて保存する', '完成した広場を歩いて確かめ、ファイルに保存する。',
                            '広場を歩いて看板・ベンチ・木が見え、書き出したファイルがある。', s)


def account_prepare(R):
    web = lambda name, ref, box, labels, w: R.img(name, f'xrift-login/{ref}', box, labels, w=w, pad=4)
    s = [
        step('新規登録の画面を開く', 'XRiftのログイン画面を開き、上部の「新規登録」を押します。すでに登録済みなら手順4へ進みます。\nhttps://app.xrift.net/login',
             web('p13-tab', 'login', (808, 200, 784, 330), ['新規登録タブ'], 70), link={'uri': 'https://app.xrift.net/login'}),
        step('登録する情報を入力する', '受信できるメールアドレス、パスワード、表示名を入力します。表示名は、XRiftでほかの人に見える名前です。',
             web('p13-fields', 'register', (808, 420, 784, 580), ['メールアドレス', 'パスワード', '表示名'], 70)),
        step('登録を完了する', '利用規約とプライバシーポリシーを読み、同意する場合は「新規登録」を押します。確認のメールが届いたら、メールの中のリンクを開きます。届かないときは、迷惑メールも確かめます。',
             web('p13-submit', 'register', (808, 970, 784, 260), ['新規登録ボタン'], 70)),
        step('ログインして設定を開く', '上部の「ログイン」に切り替え、メールアドレスとパスワードを入力して、下の「ログイン」を押します。下のURLで設定画面が開けば、準備は完了です。\nhttps://app.xrift.net/settings',
             web('p13-login', 'login', (808, 370, 784, 760), ['ログインタブ', 'ログインボタン'], 44), link={'uri': 'https://app.xrift.net/settings'}),
    ]
    return four_step_page('account-prepare', '05', CH['05'], 'XRiftのアカウントを準備する', 'XRiftに登録し、自分のアカウントで設定画面を開く。',
                          '登録したアカウントでログインし、設定画面を表示できる。', s)


def publish_prepare(R):
    s = [
        step('作品の名前と説明を入れる', 'Studioの画面に戻ります。画面のいちばん左下にある歯車を押すと、Inspectorに「シーン設定」が開きます。「公開情報」のワールド名に「空の下の小さな広場」、説明に短い紹介文を入れます。',
             [R.img('p14-gear', 'publish/publication-metadata', (0, 1500, 280, 150), ['歯車'], w=24, pad=2),
              R.img('p14-fields', 'publish/publication-metadata', (1930, 860, 460, 400), ['ワールド名', '説明'], w=56.5)]),
        step('公開の画面で紹介画像を撮る', '右上の「XRiftへ公開」を押します。「シーンから撮影」を押すと、今のシーンの見た目が紹介画像になります。',
             R.img('p14-button', 'publish/publish-button', (1900, 0, 500, 84), ['XRiftへ公開'], w=44, pad=3),
             R.img('p14-thumbnail', 'publish/publish-thumbnail', (816, 620, 768, 360), ['シーンから撮影'], w=62)),
        step('APIキーを入れる', 'APIキー（エーピーアイキー）は、p{p:account-prepare}で作ったアカウントで作品を送るための鍵です。「設定画面で取得」からXRiftの設定を開き、write:worlds（ワールドの書き込み）の権限でキーを発行します。コピーしてStudioに戻り、入力欄に貼り付けます。キーは人に見せないでください。',
             R.img('p14-key', 'publish/publish-controls', (816, 990, 768, 140), ['設定画面で取得', 'APIキー'], w=70, pad=3)),
        step('アップロードする', '「新しいワールドとして送信」になっていることを確かめ、「ワールドをアップロード」を押します。完了の表示が出たら成功です。失敗したら、表示された原因を読んで直します。',
             R.img('p14-new', 'publish/publish-controls', (816, R.rect('publish/publish-controls', '新しいワールドとして送信')[1] - 22, 768, 80), ['新しいワールドとして送信'], w=70, pad=3),
             R.img('p14-send', 'publish/publish-controls', (816, 1250, 768, 110), ['ワールドをアップロード'], w=70, pad=3)),
    ]
    return four_step_page('publish-prepare', '05', CH['05'], 'ワールドをアップロードする', '作品の名前と紹介画像を用意し、XRiftへアップロードする。',
                            'アップロード完了の表示が出る。', s)


def main(capture_root):
    R = Run(capture_root)
    book = json.loads((BOOK/'book.json').read_text())
    load = lambda key: json.loads((BOOK/'pages'/f'{key}.json').read_text())
    save = lambda page: (BOOK/'pages'/f"{page['key']}.json").write_text(json.dumps(page, ensure_ascii=False, indent=2) + '\n')
    frame = lambda page, id: next(f for f in page['frames'] if f['id'] == id)

    ORDER = ['cover', 'toc-1', 'studio-role', 'new-project', 'editor-layout', 'transform-basics', 'sky-light', 'collider-spawn',
             'material-color', 'sign', 'import-assets', 'finish-check', 'account-prepare', 'publish-prepare', 'publish-review']
    CHAPTERS = [
        ('01', 'はじめる準備', 'XRiftとStudioを知り、新しいワールドを開きます。', ['studio-role', 'new-project', 'editor-layout']),
        ('02', '形と空をつくる', '箱を台にし、空と光をつけて、歩いて確かめます。', ['transform-basics', 'sky-light', 'collider-spawn']),
        ('03', '色と絵をつける', '台と床に色をつけ、絵の看板を立てます。', ['material-color', 'sign']),
        ('04', 'モデルを置く', 'ベンチと木を置き、全体を歩いて保存します。', ['import-assets', 'finish-check']),
        ('05', 'アップロードする', 'アカウントを用意し、作品をXRiftへ送ります。', ['account-prepare', 'publish-prepare', 'publish-review']),
    ]
    TITLES = {}

    # --- step pages from the capture run
    room = {}
    for fn in [new_project, editor_layout, transform_basics, sky_light, collider_spawn,
               material_color, sign, import_assets, finish_check, account_prepare, publish_prepare]:
        page, spare = fn(R); save(page); TITLES[page['key']] = page['title']; room[page['key']] = spare

    # --- pages that keep their frames: wording only
    p = load('studio-role')
    frame(p, 'learn-01013')['text'] = CH['01']
    frame(p, 'learn-01033')['text'] = 'XRift Studio（エックスリフト スタジオ）は、ワールドを作るためのエディターです。本書では床と箱に色をつけ、絵の看板とベンチと木を置いて、空の下の小さな広場を作ります。'
    f = frame(p, 'learn-01034'); src, _ = R.cut('p3-plaza', 'beauty/landscape-front', PLAZA_BOX); f['source'] = src
    frame(p, 'learn-01035')['text'] = '本書で作る広場'
    frame(p, 'prepare-materials-body')['text'] = '本書ではPCのブラウザー版を使います。マウスとインターネット接続を用意してください。素材はすべてStudioのアセットストアから追加します。まず作って歩いてみて、アップロードの直前にXRiftのアカウントを準備します。'
    save(p); TITLES['studio-role'] = p['title']

    p = load('publish-review'); p['chapterId'] = '05'; p['title'] = 'アップロードのあとに確かめる'
    frame(p, 'four-publish-review-chapter')['text'] = CH['05']
    frame(p, 'four-publish-review-title')['text'] = p['title']
    frame(p, 'four-publish-review-step-1-body')['text'] = 'アップロード結果のURL、またはワールド一覧から自分の作品を開きます。「バージョン履歴」で「審査通過」と「現在使用中」を確かめます。審査中のときは、しばらく待ちます。'
    frame(p, 'four-publish-review-step-2-body')['text'] = '「設定」の「ワールド一覧に公開する」をオンにすると、作品が一覧に載ります。オフにすると、URLを知っている人だけが入れる限定公開になります。'
    frame(p, 'four-publish-review-step-3-body')['text'] = 'ワールドの「インスタンス」で、遊ぶ空間（部屋）を選ぶか「新規作成」で作ります。読み込みが終わったら、開始位置からベンチまで歩きます。'
    frame(p, 'four-publish-review-step-4-heading')['text'] = '友達を招く'
    frame(p, 'four-publish-review-step-4-body')['text'] = '友達と遊ぶときは、自分が入室したあとのブラウザーのURLを送ります。同じワールドでも、別のインスタンス（部屋）にいる人とは会えません。'
    p['frames'] = [f for f in p['frames'] if f['id'] not in ('guide-callout-publish-review-093', 'guide-arrow-publish-review-38', 'guide-share-label')]
    frame(p, 'beginner-publish-review-goal')['text'] = 'アップロードした作品をXRiftで開き、中を歩く。'
    frame(p, 'beginner-publish-review-check')['text'] = '確認：XRiftで自分の作品に入り、広場を歩ける。'
    save(p); TITLES['publish-review'] = p['title']

    # --- cover: the finished plaza
    p = load('cover')
    im = Image.open(R.root/R.cap(COVER_REF)['file']).convert('RGB').crop(COVER_CROP)
    for d in [BOOK/'assets', HON/'examples/assets']: im.save(d/'plaza-cover.png', optimize=True)
    frame(p, 'learn-00332')['source'] = 'assets/plaza-cover.png'
    for id in ('learn-00335', 'learn-00336'): frame(p, id)['color'] = COVER_INK
    save(p)

    # --- contents
    key = 'toc-1'; fs = chrome(key, '本書の案内', '目次', toc=False)
    fs.append(T('beginner-book-goal', 18, 47, 174, 17, 'この本のゴール：空の下に、看板・ベンチ・木のある小さな広場を作り、\nXRiftへアップロードして、その中を歩く。', 10.5, lh=1.4))
    x = 18; y = 71
    for i, (id, title, _, keys) in enumerate(CHAPTERS):
        if i == 3: x, y = 109, 71
        fs.append(T(f'four-toc-chapter-{id}', x, y, 83, 10, f'{id}  {title}', 10.5, bold=True)); y += 15
        for k in keys:
            fs.append(T(f'four-toc-link-{k}', x + 2, y, 70, 9, TITLES[k], 9.5, link={'pageKey': k}))
            fs.append(T(f'four-toc-number-{k}', x + 74, y, 9, 9, '{p:' + k + '}', 9.5, align='right', link={'pageKey': k})); y += 12
        y += 7
    save(dict(id=key, key=key, title='目次', frames=fs))

    # --- book.json
    book['pages'] = [f'pages/{k}.json' for k in ORDER]
    book['navigation']['chapters'] = [dict(id=i, title=t, description=d, pageKeys=k) for i, t, d, k in CHAPTERS]
    (BOOK/'book.json').write_text(json.dumps(book, ensure_ascii=False, indent=2) + '\n')

    # --- lessons
    m = json.loads((BOOK/'lesson-manifest-source.json').read_text())
    MAP = {'course-start-here': ('new-project', '01'), 'lesson-01-01': ('new-project', '01'), 'lesson-01-03': ('editor-layout', '01'),
           'lesson-01-02': ('transform-basics', '02'), 'lesson-01-07': ('sky-light', '02'), 'lesson-01-06': ('sky-light', '02'),
           'lesson-01-05': ('collider-spawn', '02'), 'lesson-02-03': ('material-color', '03'), 'lesson-02-04': ('sign', '03'),
           'lesson-01-04': ('import-assets', '04'), 'book-store-models': ('import-assets', '04'),
           'course-publish-account': ('account-prepare', '05'), 'course-publish-prepare': ('publish-prepare', '05'),
           'course-publish-upload': ('publish-prepare', '05'), 'course-publish-review': ('publish-review', '05'), 'course-publish-invite': ('publish-review', '05')}
    for v in m['lessons']:
        if v['slug'] in MAP:
            v['bookPageKey'], v['courseChapterId'] = MAP[v['slug']]; v['bookIncluded'] = True; v.pop('bookExclusionReason', None)
        else:
            v['bookIncluded'] = False; v.setdefault('bookExclusionReason', 'Outside the streamlined beginner book')
        if v['slug'] == 'book-store-models':
            v['sourceDocumentSha256'] = hashlib.sha256((BOOK/'pages/import-assets.json').read_bytes()).hexdigest()
    m['bookProcedures'] = []
    m.update(reviewedOn=R.manifest['capturedAt'][:10], courseChapters=len(CHAPTERS),
             courseStatus='Beginner scope: placing objects, sky and light, colours, a picture sign, store models, Play, and uploading to XRift. Interactive items and advanced lessons are excluded from this book.')
    (BOOK/'lesson-manifest-source.json').write_text(json.dumps(m, ensure_ascii=False, indent=2) + '\n')

    # --- what the reader adds from the store
    store = [('昼の青空', 'Skybox Shader', 'sky-light'), ('うさぎ', '透過画像', 'sign'), ('ベンチ', '3Dセット', 'import-assets'), ('木', '3Dセット', 'import-assets')]
    (BOOK/'materials-source.json').write_text(json.dumps(dict(schemaVersion=1, distribution='studio-asset-store', files=[], notices=[],
        storeEntries=[dict(name=n, category=c, pageKey=k) for n, c, k in store]), ensure_ascii=False, indent=2) + '\n')
    (BOOK/'materials-README.txt').write_text('はじめてのXRift Studio — 素材の準備\n\n本書の素材はすべてStudioの「素材を追加 → アセットストア」から追加します。\n・Skybox Shader：昼の青空\n・透過画像：うさぎ\n・3Dセット：ベンチ、木\n\n「3Dセット」のベンチと木はシーンへ直接追加されます。\n位置は上の行（親）に入力し、下の行の「本体」「ベンチ本体」は変更しません。\n')

    # --- record of the captures used
    rec = dict(studioVersion=R.manifest['studioVersion'], studioUrl=R.manifest['studioUrl'], capturedAt=R.manifest['capturedAt'],
               method=R.manifest['method'], script='scripts/capture-studio-screens.mjs', book=R.manifest['book'],
               crops={k: v for k, v in sorted(R.crops.items())})
    path = BOOK/'studio-captures.json'
    if path.exists(): rec['xriftWeb'] = json.loads(path.read_text()).get('xriftWeb', {})   # hand-made XRift web captures stay
    path.write_text(json.dumps(rec, ensure_ascii=False, indent=1) + '\n')
    print('spare mm per step:', json.dumps(room, ensure_ascii=False))


if __name__ == '__main__':
    main(sys.argv[1])
