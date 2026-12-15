#!/usr/bin/env python3
"""Generate an offline PS4 metadata snapshot, bitmap font and package icon."""
import argparse
import json
from pathlib import Path
import re
import unicodedata
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]

def ascii_text(value):
    return unicodedata.normalize('NFKD', value).encode('ascii', 'replace').decode()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--packages', type=Path, help='Optional FPKGi DATA catalog JSON')
    parser.add_argument('--source', type=Path, default=ROOT.parent / 'inspection/overdrive-1.0.9')
    args = parser.parse_args()
    out = ROOT / 'generated'
    out.mkdir(exist_ok=True)
    # This is data extraction only: never evaluate JavaScript from the reference archive.
    games = {}
    for line in (args.source / 'app/data/catalog.js').read_text().splitlines():
        if not re.match(r'\s*\{ "id":', line):
            continue
        # esbuild uses JavaScript hex escapes, which JSON does not accept.
        literal = re.sub(r'\\x([0-9a-fA-F]{2})', lambda m: '\\u00' + m[1], line.strip().rstrip(','))
        game = json.loads(literal)
        if game.get('platform') != 'ps4' or not re.fullmatch(r'CUSA\d{5}', game.get('id', '')):
            continue
        games[game['id']] = {key: game.get(key, '') for key in ('id', 'title', 'developer', 'releaseDate', 'publisher', 'region')}
        games[game['id']].update(genres=', '.join(game.get('genres', [])), cover=game.get('art', {}).get('cover', ''), url='', version='', firmware='', size=0)
    if args.packages:
        from urllib.parse import urlsplit, quote
        data = json.loads(args.packages.read_text())['DATA']
        for url, item in data.items():
            title_id = item.get('title_id', '')
            if not re.fullmatch(r'CUSA[0-9]{5}', title_id):
                raise ValueError('Invalid package title ID')
            parts = urlsplit(url)
            if len(url) > 2048 or parts.scheme not in ('https', 'http') or not parts.hostname or parts.username or parts.password:
                raise ValueError('Invalid package URL')
            url = quote(url, safe=':/?&=%+@,;!$()*')
            g = games.setdefault(title_id, dict(id=title_id, title=item['name'], developer='', releaseDate='', publisher='', genres=''))
            if not re.fullmatch(r'[0-9]{1,3}\.[0-9]{1,3}', item.get('version', '')):
                raise ValueError('Invalid package version')
            g.update(region=item.get('region', ''), version=item.get('version', ''), firmware=item.get('min_fw', ''),
                     size=int(item['size']), url=url, cover=item.get('cover_url', ''))
            if g['size'] < 96 or g['size'] > 1024**4:
                raise ValueError('Invalid package size')
    rows = sorted(games.values(), key=lambda g: (g['title'].casefold(), g['id']))
    if not rows:
        raise SystemExit('No PS4 entries found')
    (out / 'catalog.json').write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n')
    header = ['// Generated from Overdrive 1.0.9 PS4 catalog metadata. Package URLs from the user-supplied catalog when provided.', '#pragma once',
              '#include <stdint.h>\nstruct Game { const char* id; const char* title; const char* developer; const char* date; const char* publisher; const char* region; const char* genres; const char* version; const char* firmware; const char* cover; const char* url; uint64_t size; };',
              'static const Game GAMES[] = {']
    for g in rows:
        fields = [json.dumps(ascii_text(g[k])).replace("?", r"\?") for k in ('id', 'title', 'developer', 'releaseDate', 'publisher', 'region', 'genres', 'version', 'firmware', 'cover', 'url')]
        fields.append(str(g['size']) + 'ULL')
        header.append('    {' + ', '.join(fields) + '},')
    header += ['};', f'static constexpr int GAME_COUNT = {len(rows)};']
    (out / 'catalog.h').write_text('\n'.join(header) + '\n')
    font_path = args.source / 'app/assets/Inter-Regular.ttf'
    font = ImageFont.truetype(str(font_path), 22)
    width, height = 28, 30
    bitmap, advances = [], []
    for code in range(32, 127):
        img = Image.new('L', (width, height))
        ImageDraw.Draw(img).text((0, 0), chr(code), font=font, fill=255)
        bitmap.append('{' + ','.join(map(str, img.tobytes())) + '}')
        advances.append(str(round(font.getlength(chr(code)))))
    (out / 'font.h').write_text('// Generated Inter bitmap font; see licenses/Inter-LICENSE.txt\n#pragma once\n'
        + f'static constexpr int FONT_W = {width}, FONT_H = {height};\n'
        + 'static const unsigned char FONT_ADVANCE[] = {' + ','.join(advances) + '};\n'
        + f'static const unsigned char FONT_BITMAP[95][{width * height}] = {{\n' + ',\n'.join(bitmap) + '\n};\n')
    icon = Image.new('RGB', (512, 512), (12, 17, 28))
    draw = ImageDraw.Draw(icon)
    draw.rectangle((66, 75, 77, 288), fill=(94, 230, 185))
    draw.text((103, 86), 'OD', font=ImageFont.truetype(str(font_path), 148), fill=(237, 242, 249))
    draw.text((103, 267), 'PS4', font=ImageFont.truetype(str(font_path), 58), fill=(94, 230, 185))
    draw.text((103, 368), 'PROTOTYPE', font=ImageFont.truetype(str(font_path), 29), fill=(154, 171, 194))
    (ROOT / 'assets').mkdir(exist_ok=True)
    icon.save(ROOT / 'assets/icon0.png')
    print(f'Generated {len(rows)} PS4 metadata entries, font, and icon.')

if __name__ == '__main__':
    main()
