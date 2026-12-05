#!/usr/bin/env python3
"""Build the pages of 「はじめてのXRift Studio」 from one capture run.

    python3 scripts/make-studio-pages.py <output of capture-studio-screens.mjs>
    python3 scripts/make-tech-book.py

The capture run holds full-window PNGs and, for each one, the pixel rectangles of
what the step points at. The wording lives in resources/technical-book/manuscript.json.
This script cuts the crops, lays out the four-step pages (millimetres on A4) with red
outlines placed from those rectangles, and rewrites the cover, contents, chapters,
lesson mapping and the capture record. Needs Pillow.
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


TEXT = json.loads((BOOK/'manuscript.json').read_text())
PAGES = TEXT['pages']
CHAPTER_PAGES = {'01': ['studio-role', 'new-project', 'editor-layout'], '02': ['transform-basics', 'sky-light', 'collider-spawn'],
                 '03': ['material-color', 'import-assets', 'furnish', 'finish-check'], '04': ['account-prepare', 'publish-prepare']}
CH = {c['id']: f"{c['id']}  {c['title']}" for c in TEXT['book']['chapters']}
CHAPTER_OF = {key: id for id, keys in CHAPTER_PAGES.items() for key in keys}
GUIDE = 'https://webxr-jp.github.io/xrift-studio/guide/'
VIDEO = {'new-project': 'lesson-01-01', 'editor-layout': 'lesson-01-03', 'transform-basics': 'lesson-01-02', 'sky-light': 'lesson-01-07',
         'collider-spawn': 'lesson-01-05', 'material-color': 'lesson-02-03', 'import-assets': 'lesson-01-04'}
WORLD_REF = 'beauty/landscape-front-clean'; WORLD_BOX = (200, 330, 2000, 1100)   # the picture on p3
COVER_REF = 'beauty/portrait-clean-tall'; COVER_CROP = (207, 250, 1442, 1997); COVER_INK = '#171c24'
STORE_CATEGORY = (214, 845, 306, 133)      # 「3Dセット」 in the store's left column
STORE_ADD = (1540, 1285, 640, 84)          # the add button at the bottom of the store's detail column


def page4(key, images, links=None):
    """A four-step page: wording from the manuscript, `images` = one list of image rows per step."""
    t = PAGES[key]; links = links or {}
    steps = [dict(heading=s['heading'], body=s['body'], images=images[i], link=links.get(i)) for i, s in enumerate(t['steps'])]
    video = GUIDE + VIDEO[key] + '.html' if key in VIDEO else None
    return four_step_page(key, CHAPTER_OF[key], CH[CHAPTER_OF[key]], t['title'], t['goal'], t['check'], steps, video)


def centre(R, ref, *labels):
    rs = [R.rect(ref, l) for l in labels]
    return ((min(r[0] for r in rs) + max(r[0] + r[2] for r in rs)) / 2, (min(r[1] for r in rs) + max(r[1] + r[3] for r in rs)) / 2)


def scene(R, name, ref, at, w=1000, h=420, targets=(), mm=83, **kw):
    """A crop of the 3D view centred on the point `at`."""
    x = min(max(278, at[0] - w / 2), 1920 - w); y = min(max(138, at[1] - h / 2), 1258 - h)
    return R.img(name, ref, (x, y, w, h), targets, w=mm, **kw)


def hier(R, name, ref, labels, y=235, h=180, w=36.5): return R.img(name, ref, (0, y, 278, h), labels, w=w, pad=0)


def insp(R, name, ref, labels, y=290, h=200, w=44, **kw): return R.img(name, ref, (1930, y, 460, h), labels, w=w, **kw)


def new_project(R):
    return page4('new-project', [
        [R.img('p4-library', 'new-project/project-library', (370, 95, 1000, 300), ['新規プロジェクト'])],
        [R.img('p4-choice', 'new-project/create-choice', (806, 561, 788, 529), ['ワールドを作る'], w=70)],
        [R.img('p4-name', 'new-project/create-name', (806, 619, 788, 413), ['プロジェクト名', '作成して開く'], w=70)],
        [[R.img('p4-entities', 'editor-layout/editor-baseline', (0, 84, 278, 330), [(0, 256, 277, 144)], w=30, pad=0),
          R.img('p4-saved', 'new-project/editor-opened', (1290, 0, 440, 84), ['ブラウザに保存済み'], w=50.5)]],
    ], links={0: {'uri': 'https://webxr-jp.github.io/xrift-studio/editor.html'}})


def editor_layout(R):
    key = 'editor-layout'; t = PAGES[key]; fs = chrome(key, CH['01'], t['title'], GUIDE + VIDEO[key] + '.html')
    src, box = R.cut('p5-regions', 'editor-layout/editor-baseline', (0, 0, 2400, 1588))
    y0 = 76; s = 174 / 2400; h = 1588 * s
    fs.append(T('beginner-editor-layout-controls', 18, 62.5, 174, 12, t['controls'], 9.2, lh=1.4))
    fs.append(dict(id='diagram-image', type='image', source=src, x=18, y=y0, width=174, height=round(h, 3), fit='contain'))
    labels = ['Hierarchy', 'シーン', 'Inspector', 'Assets']
    for i, label in enumerate(labels):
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
    for (x, w), label in zip([(21, 9), (35, 35), (76, 112)], t['tableHead']):
        fs.append(T(f'layout-table-head-{x}', x, ty + 1.5, w, 8, label, 9, lh=1.35, bold=True))
    for i, row in enumerate(t['rows']):
        ry = ty + 12.5 + i * 15.5
        if i: fs.append(dict(id=f'layout-table-rule-{i}', type='vector', asset='editorial-rule', x=18, y=ry - 4.2, width=174, height=5, color='#ded8e8'))
        fs.append(T(f'layout-table-num-{i}', 21, ry, 9, 10, str(i + 1), 9.3, lh=1.35, color=PURPLE, bold=True))
        fs.append(T(f'layout-table-name-{i}', 35, ry, 38, 12, row['name'], 9.6, lh=1.3, bold=True))
        fs.append(T(f'layout-table-role-{i}', 76, ry, 112, 12, row['role'], 9.6, lh=1.4))
    fs += goal_check(key, t['goal'], t['check'])
    return dict(id=key, key=key, title=t['title'], chapterId='01', frames=fs), []


def transform_basics(R):
    g = 'transform-basics/'
    return page4('transform-basics', [
        [[hier(R, 'p6-box-row', g + 'box-gizmo', ['Boxの行']), insp(R, 'p6-dragged', g + 'box-dragged', ['位置X'])],
         scene(R, 'p6-gizmo', g + 'box-dragged', centre(R, g + 'box-dragged', 'Box'), 1000, 380, ['赤い矢印X'], pad=14)],
        [[insp(R, 'p6-numbers', g + 'box-transform', ['位置', '大きさ']),
          scene(R, 'p6-numbers-scene', g + 'box-transform', centre(R, g + 'box-transform', 'Box'), 500, 270, mm=36.5)]],
        [[insp(R, 'p6-rotate', g + 'box-rotated', ['回転Y']),
          scene(R, 'p6-rotate-scene', g + 'box-rotated', centre(R, g + 'box-rotated', 'Box'), 500, 270, mm=36.5)],
         R.img('p6-undo', g + 'box-undo', (1100, 0, 520, 84), ['元に戻す'], w=52)],
        [[hier(R, 'p6-plane-row', g + 'floor-wide', ['Planeの行']), insp(R, 'p6-floor', g + 'floor-wide', ['大きさ'])],
         scene(R, 'p6-floor-scene', g + 'floor-wide', (1000, centre(R, g + 'floor-wide', 'Box')[1] + 60), 1300, 400)],
    ])


def store_button(R, name, ref, w=83):
    """The Assets panel header with the 「アセットストア」 button."""
    x, y, bw, bh = R.rect(ref, 'アセットストア')
    return R.img(name, ref, (1920 - 680, y - 28, 680, bh + 112), ['アセットストア'], w=w, pad=3)


def sky_light(R):
    g = 'sky-light/'; box = lambda ref: centre(R, g + ref, 'Box'); sky = R.manifest['book']['sky']['name']
    return page4('sky-light', [
        [store_button(R, 'p7-store-button', g + 'store-button'),
         R.img('p7-category', g + 'sky-store', (214, 1085, 306, 135), ['SkyboxShader'], w=38.5, pad=0)],
        [R.img('p7-sky-pack', g + 'sky-apply', (524, 452, 640, 92), [tuple(R.rect(g + 'sky-store', '一日の空7つの時間帯'))], pad=0),
         R.img('p7-sky-list', g + 'sky-apply', (524, 862, 1140, 330), [sky], pad=0),
         [R.img('p7-sky-apply', g + 'sky-apply', (1664, 1190, 525, 205), ['Skyboxに設定'], w=50),
          R.img('p7-close', g + 'sky-apply', (2040, 258, 150, 84), ['閉じる'], w=24, pad=2)]],
        [[scene(R, 'p7-light-before', g + 'light-before', box('light-before'), 1000, 600, mm=40.25),
          scene(R, 'p7-light-after', g + 'light-after', box('light-after'), 1000, 600, mm=40.25)],
         [hier(R, 'p7-light-row', g + 'light-before', ['Lightの行']), insp(R, 'p7-light-rotation', g + 'light-after', ['回転'])]],
        [R.img('p7-sky-result', g + 'light-after', (278, 190, 1642, 1000), [])],
    ])


def collider_spawn(R):
    g = 'collider-spawn/'
    return page4('collider-spawn', [
        [insp(R, 'p8-collision', g + 'floor-collision', ['Collision'], 500, 220, w=62)],
        [[hier(R, 'p8-spawn-row', g + 'spawn-transform', ['SpawnPointの行']), insp(R, 'p8-spawn', g + 'spawn-transform', ['位置'])]],
        [R.img('p8-play-button', g + 'back-to-edit', (278, 84, 760, 54), ['Play'], pad=2),
         R.img('p8-play', g + 'play-start', (278, 420, 1642, 780), [])],
        [R.img('p8-stop-button', g + 'play-walk', (278, 84, 760, 54), ['Stop'], pad=2),
         R.img('p8-walk', g + 'play-walk', (278, 420, 1642, 780), [])],
    ])


def material_color(R):
    g = 'material-color/'; color = lambda name, ref: R.img(name, g + ref, (1930, 930, 460, 220), ['色の欄'], w=44)
    return page4('material-color', [
        [[hier(R, 'p9-box-row', g + 'box-material-field', ['Boxの行'], w=30),
          insp(R, 'p9-open', g + 'box-material-field', ['マテリアルを開くボタン'], 905, 150, w=50.5)]],
        [[color('p9-box-color', 'box-color'), scene(R, 'p9-box-scene', g + 'box-color', centre(R, g + 'box-color', 'Box'), 1000, 576, mm=36.5)]],
        [[hier(R, 'p9-plane-row', g + 'floor-material-field', ['Planeの行']), color('p9-floor-color', 'floor-color')]],
        [R.img('p9-result', g + 'colors-scene', (278, 300, 1642, 800), [])],
    ])


def store_pick(R, name, ref, card, w=38):
    """The store's search field with the cards it found, the chosen card outlined."""
    return R.img(name, ref, (530, 432, 500, 345), ['検索欄', card], w=w, pad=0)


def import_assets(R):
    g = 'import-assets/'; add = lambda name, ref, label, w: R.img(name, g + ref, STORE_ADD, [label], w=w)
    house = centre(R, g + 'house-transform', '家'); row = R.rect(g + 'house-transform', '親小屋の行')
    tree = R.rect(g + 'tree-transform', '親木の行'); dup = R.rect(g + 'tree-duplicate-menu', '木の行')
    return page4('import-assets', [
        [[R.img('p10-category', g + 'house-store', STORE_CATEGORY, ['3Dセット'], w=32, pad=0),
          R.img('p10-house-search', g + 'house-store', (530, 432, 500, 82), ['検索欄'], w=48.5, pad=0)],
         [R.img('p10-house-card', g + 'house-store', (530, 560, 252, 380), ['小屋のカード'], w=22, pad=0),
          add('p10-house-add', 'house-store', '小屋をシーンへ追加', 58.5)]],
        [[hier(R, 'p10-house-rows', g + 'house-transform', ['親小屋の行'], row[1] - 8, 160), insp(R, 'p10-house-position', g + 'house-transform', ['位置'])],
         scene(R, 'p10-house', g + 'house-transform', (house[0], house[1] + 10), 1100, 400)],
        [[store_pick(R, 'p10-tree-card', g + 'tree-store', '木のカード', 36.5), add('p10-tree-add', 'tree-store', '木をシーンへ追加', 44)],
         [hier(R, 'p10-tree-rows', g + 'tree-transform', ['親木の行'], tree[1] - 8, 90), insp(R, 'p10-tree-position', g + 'tree-transform', ['位置'])]],
        [[R.img('p10-duplicate', g + 'tree-duplicate-menu', (0, dup[1] - 8, 510, 240), ['複製'], w=44, pad=0),
          insp(R, 'p10-copy-position', g + 'trees-placed', ['位置'], w=36.5)],
         R.img('p10-result', g + 'trees-placed', (278, 250, 1642, 560), [])],
    ])


def furnish(R):
    g = 'furnish/'
    def step(n, key, box, w=83):
        return [[store_pick(R, f'p11-{key}-card', g + f'{key}-store', 'カード', 34), insp(R, f'p11-{key}-position', g + f'{key}-placed', ['位置'], w=46.5)],
                R.img(f'p11-{key}', g + f'{key}-placed', box, [], w=w)]
    fire = centre(R, g + 'fire-placed', 'シーン内')
    return page4('furnish', [
        step(1, 'fire', (min(max(278, fire[0] - 300), 920), fire[1] - 250, 1000, 340)),
        step(2, 'lamp', (560, 138, 980, 450), 62),
        step(3, 'bed', (300, 858, 1300, 400)),
        step(4, 'shelf', (420, 300, 1500, 958), 46),
    ])


def finish_check(R):
    g = 'finish-check/'; view = lambda name, ref: R.img(name, g + ref, (520, 270, 1200, 900), [], w=40.25)
    return page4('finish-check', [
        [R.img('p12-play', g + 'play-result', (278, 270, 1642, 988), [])],
        [[view('p12-door', 'play-door'), view('p12-inside', 'play-inside')]],
        [R.img('p12-saved', g + 'export-button', (1290, 0, 940, 84), ['ブラウザに保存済み'], pad=3)],
        [R.img('p12-export-button', g + 'export-button', (1620, 0, 610, 84), ['プロジェクトを書き出す'], w=62, pad=3),
         R.img('p12-export', g + 'export-dialog', (806, 566, 788, 518), ['ダウンロード'], w=62)],
    ])


def account_prepare(R):
    web = lambda name, ref, box, labels, w: R.img(name, f'xrift-login/{ref}', box, labels, w=w, pad=4)
    return page4('account-prepare', [
        [web('p13-tab', 'login', (808, 200, 784, 330), ['新規登録タブ'], 70)],
        [web('p13-fields', 'register', (808, 420, 784, 580), ['メールアドレス', 'パスワード', '表示名'], 70)],
        [web('p13-submit', 'register', (808, 970, 784, 260), ['新規登録ボタン'], 70)],
        [web('p13-login', 'login', (808, 370, 784, 760), ['ログインタブ', 'ログインボタン'], 44)],
    ], links={0: {'uri': 'https://app.xrift.net/login'}, 3: {'uri': 'https://app.xrift.net/settings'}})


def publish_prepare(R):
    g = 'publish/'
    return page4('publish-prepare', [
        [[R.img('p14-gear', g + 'publication-metadata', (0, 1500, 280, 150), ['歯車'], w=24, pad=2),
          R.img('p14-fields', g + 'publication-metadata', (1930, 860, 460, 400), ['ワールド名', '説明'], w=56.5)]],
        [R.img('p14-button', g + 'publish-button', (1900, 0, 500, 84), ['XRiftへ公開'], w=44, pad=3),
         R.img('p14-thumbnail', g + 'publish-thumbnail', (816, 620, 768, 360), ['シーンから撮影'], w=62)],
        [R.img('p14-key', g + 'publish-controls', (816, 990, 768, 140), ['設定画面で取得', 'APIキー'], w=70, pad=3)],
        [R.img('p14-new', g + 'publish-controls', (816, R.rect(g + 'publish-controls', '新しいワールドとして送信')[1] - 22, 768, 80), ['新しいワールドとして送信'], w=70, pad=3),
         R.img('p14-send', g + 'publish-controls', (816, 1250, 768, 110), ['ワールドをアップロード'], w=70, pad=3)],
    ])


STORE_SETS = {'import-assets': ['house', 'tree'], 'furnish': ['fire', 'lamp', 'bed', 'shelf']}   # store sets per page


def book_values(R):
    """What the capture run typed, with every store set under its own key."""
    b = dict(R.manifest['book']); b.update({f['key']: f for f in b['furnish']})
    b['tree'] = dict(b['tree'], position=b['tree']['rightPosition'])
    return b


def check_values(R):
    """The numbers the capture run typed must be the numbers the manuscript prints."""
    b = book_values(R); v = lambda xs: ' / '.join(f'{x:g}' for x in xs)
    body = lambda key: ' '.join(s['body'] for s in PAGES[key]['steps'])
    want = [('transform-basics', v(b['box']['position'])), ('transform-basics', v(b['box']['scale'])), ('transform-basics', v(b['floor']['scale'])),
            ('sky-light', v(b['light']['rotation'])), ('sky-light', b['sky']['name']), ('collider-spawn', v(b['spawn']['position'])),
            ('material-color', b['box']['color']), ('material-color', b['floor']['color']),
            ('import-assets', v(b['tree']['leftPosition'])), ('import-assets', v(b['tree']['rightPosition'])),
            *[(page, x) for page, keys in STORE_SETS.items() for k in keys for x in (b[k]['search'], b[k]['card'], v(b[k]['position']))],
            ('new-project', b['projectName']), ('publish-prepare', b['worldTitle'])]
    missing = [(key, value) for key, value in want if value not in body(key)]
    if missing: raise SystemExit(f'manuscript.json does not match the capture run: {missing}')


def main(capture_root):
    R = Run(capture_root); check_values(R)
    book = json.loads((BOOK/'book.json').read_text())
    load = lambda key: json.loads((BOOK/'pages'/f'{key}.json').read_text())
    save = lambda page: (BOOK/'pages'/f"{page['key']}.json").write_text(json.dumps(page, ensure_ascii=False, indent=2) + '\n')
    frame = lambda page, id: next(f for f in page['frames'] if f['id'] == id)
    order = ['cover', 'toc-1'] + [key for keys in CHAPTER_PAGES.values() for key in keys]
    titles = {}; room = {}

    # --- step pages from the capture run
    for fn in [new_project, editor_layout, transform_basics, sky_light, collider_spawn,
               material_color, import_assets, furnish, finish_check, account_prepare, publish_prepare]:
        page, spare = fn(R); save(page); titles[page['key']] = page['title']; room[page['key']] = spare

    # --- p3 keeps its frames: wording and the picture of the finished world
    p = load('studio-role'); t = PAGES['studio-role']
    for id, text in [('learn-01013', CH['01']), ('learn-01025', t['xrift']), ('learn-01027', t['xriftCaption']), ('learn-01033', t['studio']),
                     ('learn-01035', t['studioCaption']), ('prepare-materials-heading', t['prepareHeading']), ('prepare-materials-body', t['prepare'])]:
        frame(p, id)['text'] = text
    frame(p, 'learn-01034')['source'] = R.cut('p3-world', WORLD_REF, WORLD_BOX)[0]
    save(p); titles['studio-role'] = p['title']

    # --- cover: the finished world
    p = load('cover')
    im = Image.open(R.root/R.cap(COVER_REF)['file']).convert('RGB').crop(COVER_CROP)
    for d in [BOOK/'assets', HON/'examples/assets']: im.save(d/'world-cover.png', optimize=True)
    frame(p, 'learn-00332')['source'] = 'assets/world-cover.png'
    for id in ('learn-00335', 'learn-00336'): frame(p, id)['color'] = COVER_INK
    save(p)

    # --- contents
    key = 'toc-1'; fs = chrome(key, '本書の案内', '目次', toc=False)
    fs.append(T('beginner-book-goal', 18, 47, 174, 17, TEXT['book']['goal'], 10.5, lh=1.4))
    x = 18; y = 71
    for i, c in enumerate(TEXT['book']['chapters']):
        if i == 2: x, y = 109, 71
        fs.append(T(f"four-toc-chapter-{c['id']}", x, y, 83, 10, CH[c['id']], 10.5, bold=True)); y += 15
        for k in CHAPTER_PAGES[c['id']]:
            fs.append(T(f'four-toc-link-{k}', x + 2, y, 70, 9, titles[k], 9.5, link={'pageKey': k}))
            fs.append(T(f'four-toc-number-{k}', x + 74, y, 9, 9, '{p:' + k + '}', 9.5, align='right', link={'pageKey': k})); y += 12
        y += 7
    save(dict(id=key, key=key, title='目次', frames=fs))

    # --- book.json
    book['pages'] = [f'pages/{k}.json' for k in order]
    book['navigation']['chapters'] = [dict(id=c['id'], title=c['title'], description=c['description'], pageKeys=CHAPTER_PAGES[c['id']]) for c in TEXT['book']['chapters']]
    (BOOK/'book.json').write_text(json.dumps(book, ensure_ascii=False, indent=2) + '\n')

    # --- lessons: which published lesson each page follows
    m = json.loads((BOOK/'lesson-manifest-source.json').read_text())
    lessons = {'course-start-here': 'new-project', 'lesson-01-06': 'sky-light', 'book-store-models': 'import-assets',
               'course-publish-account': 'account-prepare', 'course-publish-prepare': 'publish-prepare', 'course-publish-upload': 'publish-prepare',
               **{slug: key for key, slug in VIDEO.items()}}
    for v in m['lessons']:
        if v['slug'] in lessons:
            v['bookPageKey'] = lessons[v['slug']]; v['courseChapterId'] = CHAPTER_OF[v['bookPageKey']]; v['bookIncluded'] = True; v.pop('bookExclusionReason', None)
        else:
            v['bookIncluded'] = False; v.setdefault('bookExclusionReason', 'Outside the streamlined beginner book')
        if v['slug'] == 'book-store-models':
            v['sourceDocumentSha256'] = hashlib.sha256((BOOK/'pages/import-assets.json').read_bytes()).hexdigest()
    m['bookProcedures'] = []
    m.update(reviewedOn=R.manifest['capturedAt'][:10], courseChapters=len(CHAPTER_PAGES),
             courseStatus='Beginner scope: placing objects, sky and light, colours, a house and furniture from the store, Play, and uploading to XRift. Pictures, interactive items and advanced lessons are excluded from this book.')
    (BOOK/'lesson-manifest-source.json').write_text(json.dumps(m, ensure_ascii=False, indent=2) + '\n')

    # --- what the reader adds from the store
    b = book_values(R)
    store = [(b['sky']['name'], 'Skybox Shader', 'sky-light')] + [(b[k]['card'], '3Dセット', page) for page, keys in STORE_SETS.items() for k in keys]
    (BOOK/'materials-source.json').write_text(json.dumps(dict(schemaVersion=1, distribution='studio-asset-store', files=[], notices=[],
        storeEntries=[dict(name=n, category=c, pageKey=k) for n, c, k in store]), ensure_ascii=False, indent=2) + '\n')
    (BOOK/'materials-README.txt').write_text(TEXT['book']['materials'])

    # --- record of the captures used
    rec = dict(studioVersion=R.manifest['studioVersion'] or R.manifest['studio']['localCheckout'], studioUrl=R.manifest['studioUrl'], capturedAt=R.manifest['capturedAt'],
               method=R.manifest['method'], script='scripts/capture-studio-screens.mjs', book=R.manifest['book'],
               crops={k: v for k, v in sorted(R.crops.items())})
    path = BOOK/'studio-captures.json'
    if path.exists(): rec['xriftWeb'] = json.loads(path.read_text()).get('xriftWeb', {})   # hand-made XRift web captures stay
    path.write_text(json.dumps(rec, ensure_ascii=False, indent=1) + '\n')
    print('spare mm per step:', json.dumps(room, ensure_ascii=False))


if __name__ == '__main__':
    main(sys.argv[1])
