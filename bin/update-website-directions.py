#!/usr/bin/env python3
"""Build a website area snapshot from an isolated game's directions export."""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def level_range(credits):
    text = credits.strip()
    if text.startswith('{') and '}' in text:
        text = text[1:text.index('}')].strip()
    else:
        text = re.match(r'\d+\s*(?:-|\s)\s*\d+|\d+\+', text).group() if re.match(r'\d+\s*(?:-|\s)\s*\d+|\d+\+', text) else ''
    match = re.fullmatch(r'(\d+)\s*(?:-|\s)\s*(\d+)', text)
    if match:
        return f'{int(match[1])}-{int(match[2])}'
    match = re.fullmatch(r'(\d+)\s*\+', text)
    if match:
        return f'{int(match[1])}+'
    if text.lower() in ('all', 'any'):
        return 'All levels'
    return 'Not specified'


def area_sort_key(area):
    levels = area['levels']
    name = area['name'].casefold()
    if levels == 'All levels':
        return (0, 0, 0, name)
    match = re.fullmatch(r'(\d+)(?:-(\d+)|(\+))', levels)
    if match:
        upper = int(match[2]) if match[2] else float('inf')
        return (1, int(match[1]), upper, name)
    return (2, 0, 0, name)


def convert(records):
    if not isinstance(records, list) or not records:
        raise ValueError('Expected a nonempty area export')
    areas = {}
    for item in records:
        if not isinstance(item, dict) or any(not isinstance(item.get(k), str) for k in ('name', 'credits', 'directions')):
            raise ValueError('Invalid area entry')
        name = item['name'].strip()
        if name in ('Gladiator Arena', 'Limbo', 'Legion Clan Hall'):
            continue
        output = item['directions'].replace('\n\r', '\n').strip()
        if not name or not output:
            raise ValueError('Empty area name or directions')
        if output == 'You are already in that area.':
            route, warnings = 'Recall (Temple of Mojo)', []
        elif output == 'No walking route to that area is currently known.':
            route, warnings = output, []
        else:
            paragraphs = output.split('\n\n')
            if len(paragraphs) != 3 or not paragraphs[0].startswith('Walking directions to '):
                raise ValueError(f'Unexpected directions for {name}: {output!r}')
            route = paragraphs[1].strip()
            warnings = [line.removeprefix('Warning: ').strip() for line in paragraphs[0].splitlines()[1:] if line.startswith('Warning: ')]
        warnings = [warning for warning in warnings if warning !=
                    'swimming can cause drowning damage; a boat or water breathing prevents it.']
        warnings = [warning.replace('unlock west requires a deep green key, which you do not have.',
                                    'unlock west requires a deep green key.') for warning in warnings]
        if name == 'The Secret Tomb':
            warnings = [warning.replace('unlock down requires a key, which you do not have.',
                                        'unlock down requires a rusty key.')
                        .replace('you may also be able to pick down.', 'The lock can also be picked.')
                        for warning in warnings]
        if route == 'No walking route to that area is currently known.' and name in {
                'Hall of Ennoble', 'Troll Den', 'City of Magic', 'Seven Deadly sins',
                'The BloodBath', 'The Moonstone Inn', 'The New BloodBath'}:
            continue
        entry = {'name': name, 'levels': level_range(item['credits']), 'route': route, 'warnings': warnings}
        if name in areas and areas[name] != entry:
            raise ValueError(f'Conflicting duplicate area: {name}')
        areas[name] = entry
    return sorted(areas.values(), key=area_sort_key)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('export', type=Path)
    args = parser.parse_args()
    areas = convert(json.loads(args.export.read_text(encoding='utf-8')))
    extras = json.loads((ROOT / 'website/data/area-extras.json').read_text(encoding='utf-8'))
    names = {area['name'] for area in areas}
    areas = sorted(areas + [area for area in extras if area['name'] not in names], key=area_sort_key)
    target = ROOT / 'website/data/areas.json'
    target.write_text(json.dumps(areas, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'Updated {target}: {len(areas)} areas. Run python3 bin/build-website.py.')


if __name__ == '__main__':
    main()
