"""Build the KEPUB used to compare linked, data URL and inline SVG rendering."""
import base64
import sys
import zipfile


def compass():
    ticks = ''.join(
        f'<path transform="rotate({angle})" d="M0 -27 V{-24 if angle % 30 == 0 else -26}"/>'
        for angle in range(0, 360, 5)
    )
    points = ''.join(
        f'<g transform="rotate({angle})"><path fill="white" d="M-5 0 L0 -{radius} L5 0 Z"/>'
        f'<path fill="black" d="M0 0 V-{radius} L5 0 Z"/></g>'
        for radius, start in [(19, 45), (34, 0)] for angle in range(start, 360, 90)
    )
    sides = ''.join(
        f'<g transform="rotate({angle})"><path d="M35 0 H84 M40 -2 H72 M40 2 H72"/>'
        '<path fill="black" d="M44 0 L50 -5 L56 0 L50 5 Z M76 0 L80 -2 L84 0 L80 2 Z"/>'
        '<circle cx="50" r="1.5" fill="white"/></g>'
        for angle in (0, 180)
    )
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="180" height="72" viewBox="0 0 180 72">
<g transform="translate(90 36)" fill="none" stroke="black" stroke-width=".55">
{sides}<circle r="30" stroke-width="1"/><circle r="28"/>{ticks}<circle r="23"/>
{points}<circle r="5" fill="white"/><circle r="3" fill="black"/>
</g></svg>'''


def build(path):
    svg = compass()
    data = base64.b64encode(svg.encode()).decode()
    with zipfile.ZipFile(path, 'x') as book:
        book.writestr('mimetype', 'application/epub+zip')
        book.writestr('META-INF/container.xml', '''<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>''')
        book.writestr('content.opf', '''<package version="3.0" xmlns="http://www.idpf.org/2007/opf" unique-identifier="id">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:identifier id="id">urn:nickelfix:svg</dc:identifier><dc:language>en</dc:language><dc:title>SVG images</dc:title>
<meta property="dcterms:modified">2026-12-20T00:00:00Z</meta></metadata>
<manifest><item id="page" href="page.xhtml" media-type="application/xhtml+xml" properties="svg nav"/>
<item id="art" href="compass.svg" media-type="image/svg+xml"/>
<item id="control" href="bars.png" media-type="image/png"/></manifest>
<spine><itemref idref="page"/></spine></package>''')
        book.writestr('compass.svg', svg)
        book.writestr('bars.png', base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAGQAAAAGCAAAAAAQtWTZAAAAGElEQVR4nGP4DwIMIEA7Fg2NHrVkMFsCALM4KuSSIQs8AAAAAElFTkSuQmCC'))
        book.writestr('page.xhtml', f'''<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">
<head><title>SVG images</title><style>
img,svg {{display:block;width:300px;height:120px;margin:auto}} p {{margin:0}} #bars {{height:18px}}
</style></head><body><div id="book-columns"><div id="book-inner">
<p><span class="koboSpan" id="kobo.1.1">Linked SVG</span></p><img src="compass.svg" alt="Compass"/>
<p><span class="koboSpan" id="kobo.2.1">Data URL</span></p><img src="data:image/svg+xml;base64,{data}" alt="Compass"/>
<p><span class="koboSpan" id="kobo.3.1">Inline SVG</span></p>{svg}
<p><span class="koboSpan" id="kobo.4.1">PNG</span></p><img id="bars" src="bars.png" alt="Stripes"/>
<nav epub:type="toc" style="display:none"><ol><li><a href="page.xhtml">Images</a></li></ol></nav>
</div></div></body></html>''')


if __name__ == '__main__':
    build(sys.argv[1])
