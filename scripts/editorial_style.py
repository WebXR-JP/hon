"""Shared typography and callout frames for the book and reusable library blocks."""
FONT = 'Noto Sans JP'
INK = '#11213a'
BLUE = '#1961b3'
MUTED = '#50617b'
STYLES = {
    'point': ('ポイント', 'tip', '#edf5ff', BLUE),
    'tip': ('ヒント', 'tip', '#fff5e5', '#e89324'),
    'note': ('補足', 'file', '#f2f5fa', '#63748b'),
    'warning': ('注意', 'warning', '#fff0e7', '#d97927'),
    'important': ('重要', 'warning', '#fff0e7', '#d97927'),
    'try': ('やってみよう', 'pointer', '#fff0f2', '#ed6372'),
    'check': ('確認', 'check', '#edf7ef', '#438b57'),
    'question': ('質問', 'question', '#f3f0fc', '#8062ba'),
    'answer': ('答え', 'check', '#edf7ef', '#438b57'),
    'memo': ('メモ', 'file', '#f2f5fa', '#63748b'),
    'reference': ('参照', 'link', '#f2f5fa', '#63748b'),
}


def callout_frames(kind, value, width=166, height=36, font='@sans'):
    title, symbol, background, accent = STYLES[kind]
    def t(x, y, w, h, value, size, **kw):
        return dict(id='replace-at-load',type='text',x=x,y=y,width=w,height=h,text=value,
                    fontFamily=font,fontSize=size,lineHeight=1.6,color=INK,**kw)
    return [
        t(0,0,width,height,'',4,background=background,borderRadius=2),
        dict(id='replace-at-load',type='vector',asset=symbol,x=5,y=3,width=8,height=8,color=accent),
        t(16,3,width-23,9,title,12,bold=True) | dict(color=accent,lineHeight=1.3),
        t(6,13,width-12,height-15,value,10) | dict(lineHeight=1.5),
    ]


def block_definition(kind, label, value):
    title=STYLES[kind][0]
    return dict(id=kind,name=label,category='教材記号',description=title+'を本文の途中へ配置',
                tags=[label,title,'callout','補足'],frames=callout_frames(kind,value))
