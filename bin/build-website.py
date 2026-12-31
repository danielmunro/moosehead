#!/usr/bin/env python3
"""Build the small, dependency-free Moosehead website."""
from pathlib import Path
import html
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[1] / 'website'
PAGES = {
    'home': ('The world is waiting', '/', '''
<section class="hero" aria-labelledby="hero-title"><div class="hero-image"></div><div class="hero-shade"></div><div class="wrap hero-content">
  <p class="eyebrow"><span class="dot"></span> A classic multiplayer text adventure</p>
  <h1 id="hero-title">A world worth<br><em>getting lost in.</em></h1>
  <p class="hero-copy">Old roads. Unfinished stories. A world that waits for no one. Your next adventure begins in Moosehead.</p>
  <div class="actions"><a class="button primary" href="/play/">Start your journey <span>↗</span></a><a class="button ghost" href="/areas/">Explore areas <span>→</span></a></div>
</div><div class="hero-bottom wrap"><span>EST. IN ADVENTURE</span><a href="#discover">SCROLL TO DISCOVER <span>↓</span></a><span>01 / 04</span></div></section>
<section id="discover" class="intro wrap section"><div><p class="eyebrow gold">A WORLD IN WORDS</p><h2>Come for the adventure.<br><em>Stay for the stories.</em></h2></div><div><p class="lede">Moosehead SLED is a free multiplayer dungeon (MUD) told entirely through text. Explore its cities and wilds, build a character that's yours, and find out what lies beyond the next door.</p><a class="text-link" href="/play/">New to MUDs? Start here <span>↗</span></a></div></section>
<section class="features wrap"><article><span class="card-number">01 / EXPLORE</span><h3>Follow the road.</h3><p>Wander familiar streets, forgotten halls, and places best approached with a little preparation.</p></article><article><span class="card-number">02 / BECOME</span><h3>Make your mark.</h3><p>Choose a race and class, learn skills, collect equipment, and shape your own way through the world.</p></article><article><span class="card-number">03 / BELONG</span><h3>Find your people.</h3><p>Adventure alongside other players, join a clan, or hire companions when the road gets dangerous.</p></article></section>
<section class="callout wrap section"><div><p class="eyebrow gold">THE GATE IS OPEN</p><h2>Ready when you are.</h2><p>All you need is a browser and a little curiosity.</p></div><div class="connect"><span>CONNECT TO THE GAME</span><code>mooseheadsled.net <b>: 4000</b></code><button class="copy" data-copy="mooseheadsled.net 4000">COPY ADDRESS</button></div></section>'''),
    'play': ('How to play', '/play/', '''
<section class="page-head wrap"><p class="eyebrow gold">YOUR FIRST STEPS</p><h1>Every story<br><em>starts somewhere.</em></h1><p>New to Moosehead, or new to MUDs altogether? Here's how to find your footing.</p></section>
<section class="wrap guide-layout section"><div class="guide-main"><article class="guide-step"><span>01</span><div><h2>Connect to the game</h2><p><a class="button primary" href="/client/">Play in your browser ↗</a></p><p>Or open your favorite MUD client and connect to <strong>mooseheadsled.net</strong> on port <strong>4000</strong>. You can also use a terminal:</p><div class="code-line"><code>telnet mooseheadsled.net 4000</code><button class="copy" data-copy="telnet mooseheadsled.net 4000">COPY</button></div></div></article>
<article class="guide-step"><span>02</span><div><h2>Create your account</h2><p>At the <code>Name:</code> prompt, enter <code>@signup</code> and follow the prompts. You'll verify your email, then create a character from the account menu. Returning players can use <code>@account</code> to sign in.</p><p>Have an older character? Sign in to your account first and choose the option to claim an existing character.</p></div></article>
<article class="guide-step"><span>03</span><div><h2>Find your feet</h2><p>The world responds to short commands. Try <code>look</code> to see your surroundings, a direction like <code>north</code> to move, and <code>help</code> whenever you need a hand.</p><div class="commands"><div><code>look</code><span>See the room around you</span></div><div><code>inventory</code><span>Check what you're carrying</span></div><div><code>equipment</code><span>See what you're wearing</span></div><div><code>score</code><span>Review your character</span></div><div><code>help &lt;topic&gt;</code><span>Learn about a command or skill</span></div></div></div></article>
<article class="guide-step"><span>04</span><div><h2>Make it your own</h2><p>Experiment, ask questions, and take your time. You can keep multiple characters under one account. Type <code>camp</code> to return to character selection, or <code>quit</code> to leave the game.</p></div></article></div><aside class="guide-aside"><p class="eyebrow gold">A NOTE FOR NEWCOMERS</p><h3>No map required.<br><em>Curiosity helps.</em></h3><p>A MUD is a shared world described in words. Read the room, type what you want to do, and see where the story takes you.</p><a class="text-link" href="/characters/">Explore races & classes ↗</a></aside></section>'''),
    'client': ('Play in your browser', '/client/', '''
<section class="wrap game-client-section"><div class="game-client-heading"><div><p class="eyebrow gold">MOOSEHEAD SLED</p><h1>Your adventure awaits.</h1></div><div class="game-connection-wrap"><span class="game-connection-dot"></span><span id="game-connection" role="status">Connecting…</span></div></div>
<div class="game-terminal-frame"><div class="game-terminal-bar"><span>THE WORLD IN WORDS</span><div><button id="game-connect" type="button" hidden>Connect</button><button id="game-disconnect" type="button" hidden>Disconnect</button></div></div><div class="game-terminal-output"><div id="game-terminal" aria-label="Game output"></div></div><form id="game-command" autocomplete="off"><label for="game-input">COMMAND</label><input id="game-input" type="text" maxlength="254" disabled spellcheck="false" autocapitalize="off" autocomplete="off" aria-label="Game command"><button id="game-submit" type="submit" disabled>Send ↵</button></form></div><p class="game-client-note">Type <code>@signup</code> to create an account, or <code>@account</code> to sign in. Use the up and down arrows for command history. <a href="/play/">Need a hand? Read the guide ↗</a></p><noscript>JavaScript is required to play in your browser. You can also connect with a MUD client at mooseheadsled.net:4000.</noscript></section>'''),
    'news': ('News', '/news/', '''
<section class="page-head wrap"><p class="eyebrow gold">NOTES FROM MOOSEHEAD</p><h1>Word from<br><em>the world.</em></h1><p>A few of the latest additions and changes, from the people keeping the adventure going.</p></section>
<section class="wrap news-list section"><article class="news-row"><div><span class="card-number">GAME UPDATE</span><span class="news-version">v5.1</span></div><div><h2>A little more company.</h2><p>The Mercenary's Guild in New Thalos is open. Hire guardians, healers, and strikers to help face the dangers ahead. You can now use carried gold as well as vault gold when hiring.</p><a class="text-link" href="https://github.com/danielmunro/moosehead/releases/tag/v5.1">View release ↗</a></div></article><article class="news-row"><div><span class="card-number">FOR ADVENTURERS</span><span class="news-version">IN GAME</span></div><div><h2>One account, many stories.</h2><p>Use an account to keep your characters together. Sign in at the game's name prompt, then choose a character or create a new one.</p><a class="text-link" href="/play/">Getting started ↗</a></div></article><div class="news-footer"><p>Want the full history?</p><a class="text-link" href="https://github.com/danielmunro/moosehead/releases">Browse all releases ↗</a></div></section>'''),
    'status': ('Game status', '/status/', '''
<section class="page-head wrap"><p class="eyebrow gold">THE WORLD RIGHT NOW</p><h1>Is the road<br><em>open?</em></h1><p>A quick look at whether the game's service is responding.</p></section>
<section class="wrap section status-layout"><div class="status-card"><div class="status-top"><span class="status-icon" id="status-icon">◌</span><div><p class="eyebrow gold">MOOSEHEAD</p><h2 id="status-title">Checking the game...</h2></div></div><p id="status-detail" aria-live="polite">Checking whether the game is responding.</p><div class="status-meta"><span>GAME ADDRESS</span><code>mooseheadsled.net:4000</code></div><div class="status-meta"><span>GAME VERSION</span><code id="status-version">—</code></div><button class="button secondary" id="status-refresh">Check again ↻</button></div><aside class="status-note"><p class="eyebrow gold">GOOD TO KNOW</p><h3>Keep a light on.</h3><p>This check reads the game's API and does not verify login or gameplay. If the game is unavailable, try again a little later.</p><a class="text-link" href="/play/">How to connect ↗</a></aside></section>'''),
}


def clean_description(text):
    text = re.sub(r'\{.', '', text.replace('\n\r', '\n').replace('\r\n', '\n'))
    paragraphs = text.strip().split('\n\n')
    return html.escape('\n\n'.join(' '.join(line.strip() for line in paragraph.splitlines()) for paragraph in paragraphs))


def reference_cards(kind):
    records = json.loads((ROOT / 'data' / f'{kind}.json').read_text(encoding='utf-8'))
    cards = []
    for item in records:
        name = html.escape(item['name'].title())
        if kind == 'races':
            meta = f"{html.escape(item['size'].title())} · {html.escape(str(item['creationPoints']))} creation points"
            stats = item.get('stats', {})
            details = '<div class="reference-stats">' + ''.join(
                f'<span>{label.upper()} <b>{html.escape(str(stats.get(label, "—")))}</b></span>'
                for label in ('str', 'int', 'wis', 'dex', 'con', 'cha')
            ) + '</div>'
            skills = [html.escape(skill) for skill in item.get('skills', []) if isinstance(skill, str) and skill]
            if skills:
                details += '<p class="reference-skills"><strong>Innate skills:</strong> ' + ', '.join(skills) + '</p>'
        else:
            meta = f"Primary: {html.escape(item['primary_attribute'].title())} · Default weapon: {html.escape(item['starting_weapon'].title())}"
            details = f"<p class=\"reference-skills\"><strong>Secondary attribute:</strong> {html.escape(item['secondary_attribute'].title())}</p>"
        description = clean_description(item.get('description', 'See the in-game help for more information.'))
        anchor = re.sub(r'[^a-z0-9-]+', '-', item['name'].lower()).strip('-')
        prefix = 'race' if kind == 'races' else 'class'
        portrait = None
        if kind == 'races':
            portrait_file = ROOT / 'assets' / 'races' / f'{anchor}.jpg'
            portrait_version = hashlib.sha256(portrait_file.read_bytes()).hexdigest()[:12]
            portrait = f'/assets/races/{anchor}.jpg?v={portrait_version}'
        artwork = f'<img class="race-artwork" src="{portrait}" alt="Illustration of a {name}" loading="lazy">' if portrait else ''
        cards.append(f'<details class="reference-card" id="{prefix}-{anchor}"><summary><span><strong>{name}</strong><small>{meta}</small></span><span class="reference-plus" aria-hidden="true"></span></summary><div class="reference-body">{artwork}{details}<p class="reference-description">{description}</p></div></details>')
    return ''.join(cards)


def reference_page():
    equipment = 'https://docs.google.com/spreadsheets/d/1ZtGP1EvX6mS6D_E57067qJYIVuVS6fQpzZF7GdRK9vA/edit?gid=918610314#gid=918610314'
    return f'''
<section class="page-head wrap"><p class="eyebrow gold">CHARACTER REFERENCE</p><h1>Who will<br><em>you become?</em></h1><p>Explore Moosehead's races and classes. Open an entry for its details and in-game description.</p><div class="reference-jump"><a href="#races">Races ↓</a><a href="#classes">Classes ↓</a><a href="{equipment}">Equipment list ↗</a></div><div class="reference-search"><label for="reference-search">SEARCH RACES & CLASSES</label><input id="reference-search" type="search" placeholder="Search by name or description" autocomplete="off"><span id="reference-count" aria-live="polite"></span></div></section>
<section class="wrap section reference-section" id="races"><div class="reference-heading"><div><p class="eyebrow gold">FIND YOUR BEGINNING</p><h2>Races</h2></div><p>Starting attributes, innate skills, and creation points vary by race. Creation points affect the experience needed to level.</p></div><div class="reference-grid">{reference_cards('races')}</div></section>
<section class="wrap section reference-section reference-classes" id="classes"><div class="reference-heading"><div><p class="eyebrow gold">CHOOSE YOUR PATH</p><h2>Classes</h2></div><p>Classes shape your skills, spells, and fighting style. Descriptions are drawn from the game's help files.</p></div><div class="reference-grid">{reference_cards('classes')}</div><p class="reference-note">These details are a snapshot of the in-game reference. For the latest information, use <code>help &lt;name&gt;</code> in Moosehead.</p></section>
<section class="wrap reference-equipment"><div><p class="eyebrow gold">GEAR FOR THE ROAD</p><h2>Find the right equipment.</h2><p>Browse the community equipment list for items and their details.</p></div><a class="button primary" href="{equipment}">Open equipment list ↗</a></section>'''


def areas_page():
    areas = json.loads((ROOT / 'data' / 'areas.json').read_text(encoding='utf-8'))
    alternatives = json.loads((ROOT / 'data' / 'area-alternatives.json').read_text(encoding='utf-8'))
    notes = json.loads((ROOT / 'data' / 'area-notes.json').read_text(encoding='utf-8'))
    rows = []
    for area in areas:
        if area['route'] == 'No walking route to that area is currently known.':
            area = {**area, **alternatives.get(area['name'], {})}
        name, levels, route = (html.escape(area[key]) for key in ('name', 'levels', 'route'))
        if levels not in ('All levels', 'Not specified'):
            levels = 'Levels ' + levels
        warnings = ''.join(f'<li>{html.escape(warning)}</li>' for warning in area['warnings'] + notes.get(area['name'], []))
        warning_html = f'<ul class="area-warnings">{warnings}</ul>' if warnings else ''
        alternative = area.get('alternative')
        alternative_html = ''
        if alternative:
            intro = html.escape(alternative['intro'])
            alternative_route = html.escape(alternative['route'])
            alternative_html = f'<p class="area-alternative">{intro}<br><code>{alternative_route}</code></p>'
        rows.append(f'<article class="area-row"><div><h2>{name}</h2><span class="area-level">{levels}</span></div><div><code>{route}</code>{warning_html}{alternative_html}</div></article>')
    return f'''
<section class="page-head wrap"><p class="eyebrow gold">FIND YOUR WAY</p><h1>Where will<br><em>you wander?</em></h1><p>Directions from recall at the Temple of Mojo, with recommended area levels.</p><div class="reference-search"><label for="area-search">SEARCH AREAS</label><input id="area-search" type="search" placeholder="Search by area name or level" autocomplete="off"><span id="area-count" aria-live="polite"></span></div></section>
<section class="wrap section area-section"><p class="area-intro">Directions use <code>n</code>, <code>e</code>, <code>s</code>, <code>w</code>, <code>u</code>, and <code>d</code>; a number means repeat the direction. Follow door commands as shown. Some destinations require spells, portals, or special access. Routes and obstacles can change, and these directions are a snapshot. In game, use <code>directions &lt;area&gt;</code> for a route from your current location.</p><div class="area-list">{''.join(rows)}</div><p id="area-empty" hidden>No areas match your search.</p></section>'''


PAGES['areas'] = ('Areas & directions', '/areas/', areas_page())
PAGES['characters'] = ('Races & classes', '/characters/', reference_page())


DESCRIPTIONS = {
    'home': 'Play Moosehead SLED, a free multiplayer MUD. Explore a fantasy world, build a character, and adventure with other players.',
    'client': 'Play Moosehead SLED in your browser, a free multiplayer MUD.',
    'play': 'Learn how to connect to Moosehead SLED, create an account, and begin playing the free multiplayer MUD.',
    'areas': 'Find area levels and directions from recall in Moosehead SLED, a free multiplayer MUD.',
    'characters': 'Explore the playable races and classes of Moosehead SLED, a free fantasy MUD.',
    'news': 'Read the latest news and updates from Moosehead SLED, a free multiplayer MUD.',
    'status': 'Check the current game status of Moosehead SLED, a free multiplayer MUD.',
}


def render(key, title, path, content):
    page_title = 'Moosehead SLED | Free Multiplayer MUD' if key == 'home' else f'{title} | Moosehead SLED'
    description = html.escape(DESCRIPTIONS[key], quote=True)
    canonical = html.escape('https://mooseheadsled.net' + path, quote=True)
    stylesheet_version = hashlib.sha256((ROOT / 'assets' / 'site.css').read_bytes()).hexdigest()[:12]
    script_version = hashlib.sha256((ROOT / 'assets' / 'site.js').read_bytes()).hexdigest()[:12]
    links = [('home', 'Home', '/'), ('play', 'How to play', '/play/'), ('areas', 'Areas', '/areas/'), ('characters', 'Races & classes', '/characters/'), ('news', 'News', '/news/'), ('status', 'Status', '/status/')]
    nav = ''.join(f'<a href="{url}"'+(' aria-current="page"' if key == name else '')+f'>{label}</a>' for name,label,url in links)
    nav += '<a href="https://docs.google.com/spreadsheets/d/1ZtGP1EvX6mS6D_E57067qJYIVuVS6fQpzZF7GdRK9vA/edit?gid=918610314#gid=918610314" target="_blank" rel="noopener noreferrer">Equipment ↗</a>'
    client_assets = ''
    if key == 'client':
        telnet_version = hashlib.sha256((ROOT / 'assets' / 'telnet.js').read_bytes()).hexdigest()[:12]
        client_version = hashlib.sha256((ROOT / 'assets' / 'client.js').read_bytes()).hexdigest()[:12]
        client_assets = ('<link rel="stylesheet" href="/assets/vendor/xterm/xterm.css">'
                         '<script defer src="/assets/vendor/xterm/xterm.js"></script>'
                         '<script defer src="/assets/vendor/xterm-fit/addon-fit.js"></script>'
                         f'<script defer src="/assets/telnet.js?v={telnet_version}"></script>'
                         f'<script defer src="/assets/client.js?v={client_version}"></script>')
    body_class = ' class="game-client-page"' if key == 'client' else ''
    return f'''<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><meta name="theme-color" content="#111b19"><meta name="description" content="{description}"><link rel="canonical" href="{canonical}"><title>{html.escape(page_title)}</title><link rel="icon" href="/assets/favicon.svg" type="image/svg+xml"><link rel="stylesheet" href="/assets/site.css?v={stylesheet_version}"><script defer src="/assets/site.js?v={script_version}"></script>{client_assets}</head>
<body{body_class}><a class="skip" href="#main">Skip to content</a><header class="site-header"><div class="wrap header-inner"><a class="brand" href="/" aria-label="Moosehead home"><span class="brand-mark">✦</span><span>MOOSEHEAD<small class="brand-sub">A WORLD IN WORDS</small></span></a><nav aria-label="Main navigation">{nav}</nav><a class="header-cta" href="/play/">PLAY THE GAME <span>↗</span></a></div></header><main id="main">{content}</main><footer class="site-footer"><div class="wrap footer-inner"><div><a class="brand footer-brand" href="/"><span class="brand-mark">✦</span><span>MOOSEHEAD</span></a><p>An old world. A story still unfolding.</p></div><div class="footer-links"><a href="/play/">How to play</a><a href="/characters/">Races & classes</a><a href="/areas/">Areas & directions</a><a href="https://docs.google.com/spreadsheets/d/1ZtGP1EvX6mS6D_E57067qJYIVuVS6fQpzZF7GdRK9vA/edit?gid=918610314#gid=918610314" target="_blank" rel="noopener noreferrer">Equipment ↗</a><a href="/status/">Game status</a><a href="https://github.com/danielmunro/moosehead">Source code ↗</a></div></div><div class="wrap footer-bottom"><span>BUILT FOR THE CURIOUS</span><span>MOOSEHEADSLED.NET : 4000</span></div></footer></body></html>'''


def main():
    for key, (title, url, content) in PAGES.items():
        target = ROOT / 'index.html' if url == '/' else ROOT / url.strip('/') / 'index.html'
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(render(key, title, url, content), encoding='utf-8')
    urls = ''.join(f'<url><loc>https://mooseheadsled.net{html.escape(url)}</loc></url>'
                   for _, url, _ in PAGES.values())
    (ROOT / 'sitemap.xml').write_text('<?xml version="1.0" encoding="UTF-8"?>\n'
                                      '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">'
                                      + urls + '</urlset>\n', encoding='utf-8')
    (ROOT / 'robots.txt').write_text('User-agent: *\nAllow: /\n'
                                      'Sitemap: https://mooseheadsled.net/sitemap.xml\n', encoding='utf-8')


if __name__ == '__main__':
    main()
