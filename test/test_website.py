import importlib.util
import json
from pathlib import Path
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('website_status', ROOT / 'deploy/website/status.py')
status = importlib.util.module_from_spec(spec)
spec.loader.exec_module(status)
builder_spec = importlib.util.spec_from_file_location('website_builder', ROOT / 'bin/build-website.py')
builder = importlib.util.module_from_spec(builder_spec)
builder_spec.loader.exec_module(builder)
updater_spec = importlib.util.spec_from_file_location('website_updater', ROOT / 'bin/update-website-reference.py')
updater = importlib.util.module_from_spec(updater_spec)
updater_spec.loader.exec_module(updater)


class FakeResponse:
    def __enter__(self):
        return self

    def __exit__(self, *args):
        return False

    def read(self, limit):
        return json.dumps({'build': 'v5.1'}).encode()


class WebsiteBuildTest(unittest.TestCase):
    def test_generated_pages_match_source(self):
        for key, (title, url, content) in builder.PAGES.items():
            with self.subTest(page=key):
                target = ROOT / 'website/index.html' if url == '/' else ROOT / 'website' / url.strip('/') / 'index.html'
                self.assertEqual(target.read_text(encoding='utf-8'), builder.render(key, title, url, content))

    def test_play_guide_links_to_browser_client(self):
        self.assertIn('href="/client/"', builder.PAGES['play'][2])

    def test_browser_client_includes_terminal_and_local_assets(self):
        page = builder.render('client', *builder.PAGES['client'])
        self.assertIn('class="game-client-page"', page)
        self.assertIn('class="game-terminal-output"', page)
        self.assertIn('id="game-terminal"', page)
        self.assertIn('id="game-input"', page)
        self.assertIn('/assets/vendor/xterm/xterm.js', page)
        self.assertIn('/assets/telnet.js?', page)
        self.assertIn('/assets/client.js?', page)

    def test_search_metadata_includes_game_name_and_mud(self):
        for key, (title, url, content) in builder.PAGES.items():
            with self.subTest(page=key):
                page = builder.render(key, title, url, content)
                self.assertIn('Moosehead SLED', page)
                self.assertIn('MUD', page)
                self.assertIn(f'rel="canonical" href="https://mooseheadsled.net{url}"', page)

    def test_sitemap_lists_every_page(self):
        import xml.etree.ElementTree as ET
        root = ET.parse(ROOT / 'website/sitemap.xml').getroot()
        urls = [node.text for node in root.findall('{http://www.sitemaps.org/schemas/sitemap/0.9}url/{http://www.sitemaps.org/schemas/sitemap/0.9}loc')]
        self.assertEqual(set(urls), {'https://mooseheadsled.net' + item[1] for item in builder.PAGES.values()})


class WebsiteReferenceTest(unittest.TestCase):
    def test_reference_includes_every_game_race_and_class(self):
        page = builder.PAGES['characters'][2]
        total = sum(len(json.loads((ROOT / 'website/data' / (kind + '.json')).read_text()))
                    for kind in ('races', 'classes'))
        self.assertEqual(page.count('class="reference-card"'), total)

    def test_each_race_has_an_available_portrait(self):
        races = json.loads((ROOT / 'website/data/races.json').read_text())
        page = builder.PAGES['characters'][2]
        for race in races:
            with self.subTest(race=race['name']):
                path = f"assets/races/{race['name']}.jpg"
                self.assertTrue((ROOT / 'website' / path).is_file())
                self.assertIn('/' + path, page)

    def test_reference_removes_game_color_codes(self):
        self.assertEqual(builder.clean_description('{WBright{x text'), 'Bright text')

    def test_reference_escapes_game_description(self):
        self.assertEqual(builder.clean_description('<script>'), '&lt;script&gt;')

    def test_reference_links_to_equipment_list(self):
        page = builder.PAGES['characters'][2]
        self.assertIn('1ZtGP1EvX6mS6D_E57067qJYIVuVS6fQpzZF7GdRK9vA', page)

    @patch.object(updater, 'urlopen')
    def test_reference_refresh_rejects_incomplete_records(self, request):
        request.return_value.__enter__.return_value.read.return_value = b'[{"name":"elf"}]'
        with self.assertRaises(ValueError):
            updater.fetch_reference('http://example.test', 'races')

    def test_header_and_footer_equipment_links_open_in_new_tabs(self):
        page = builder.render('home', *builder.PAGES['home'])
        self.assertEqual(page.count('target="_blank" rel="noopener noreferrer">Equipment ↗</a>'), 2)

    def test_reference_has_a_search_field(self):
        self.assertIn('id="reference-search"', builder.PAGES['characters'][2])

    def test_pages_do_not_link_to_removed_world_page(self):
        for key, (title, url, content) in builder.PAGES.items():
            with self.subTest(page=key):
                self.assertNotIn('href="/world/"', builder.render(key, title, url, content))

    def test_game_name_has_no_leading_article(self):
        for key, (title, url, content) in builder.PAGES.items():
            with self.subTest(page=key):
                self.assertNotIn('the Moosehead', builder.render(key, title, url, content))


class WebsiteAreasTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location('area_updater', ROOT / 'bin/update-website-directions.py')
        cls.updater = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.updater)

    def test_level_ranges_from_area_credits(self):
        for source, expected in [('{ 1 10} Builder Area', '1-10'), ('{35-51} Builder Area', '35-51'),
                                 ('{ 51+ } Builder Area', '51+'), ('{ All } Builder Area', 'All levels'),
                                 ('20-45 Builder Area', '20-45'), ('{Clan} Builder Area', 'Not specified')]:
            with self.subTest(source=source):
                self.assertEqual(self.updater.level_range(source), expected)

    def test_areas_are_ordered_by_level_then_name(self):
        areas = [{'name': name, 'levels': levels} for name, levels in [
            ('Unknown', 'Not specified'), ('High', '51+'), ('Wide', '1-20'),
            ('Zebra', '1-5'), ('Any', 'All levels'), ('Alpha', '1-5'), ('Mid', '5-10')]]
        result = sorted(areas, key=self.updater.area_sort_key)
        self.assertEqual([area['name'] for area in result],
                         ['Any', 'Alpha', 'Zebra', 'Wide', 'Mid', 'High', 'Unknown'])

    def test_disconnected_areas_are_excluded_but_new_routes_are_kept(self):
        base = {'name': 'Troll Den', 'credits': '{10 15} Builder',
                'directions': 'No walking route to that area is currently known.'}
        self.assertEqual(self.updater.convert([base]), [])
        base['directions'] = 'Walking directions to Troll Den:\n\r\n\rn\n\r\n\rRoutes may change.\n\r'
        self.assertEqual(self.updater.convert([base])[0]['route'], 'n')

    def test_route_preserves_warnings_and_commands(self):
        result = self.updater.convert([{'name': 'Forest', 'credits': '{ 5 10} Author',
                                       'directions': 'Walking directions to Forest:\n\rWarning: this route requires flight.\n\r\n\r2s, open east, e\n\r\n\rRoutes may change.\n\r'}])
        self.assertEqual(result[0], {'name': 'Forest', 'levels': '5-10', 'route': '2s, open east, e',
                                     'warnings': ['this route requires flight.']})

    def test_all_snapshot_areas_are_on_page(self):
        areas = json.loads((ROOT / 'website/data/areas.json').read_text())
        self.assertEqual(builder.PAGES['areas'][2].count('class="area-row"'), len(areas))

    def test_verified_alternatives_are_visible(self):
        page = builder.PAGES['areas'][2]
        self.assertIn('cast gate jury, n, 2e, enter mirror', page)
        self.assertIn('3s, 2e, 2s, 10e, n, enter oasis', page)
        self.assertIn('this does not include a complete route from recall', page)

    def test_altirin_has_walking_alternative(self):
        page = builder.PAGES['areas'][2]
        self.assertIn('stone archway at the entrance to Hell', page)
        self.assertIn('5w, enter mirror', page)

    def test_area_page_is_searchable_and_explains_origin(self):
        page = builder.PAGES['areas'][2]
        self.assertIn('id="area-search"', page)
        self.assertIn('Temple of Mojo', page)



class WebsiteStatusTest(unittest.TestCase):
    def setUp(self):
        status.cached_at = 0
        status.cached_status = {'online': False}

    @patch.object(status, 'urlopen', return_value=FakeResponse())
    def test_successful_game_response(self, request):
        self.assertEqual(status.game_status(), {'online': True, 'build': 'v5.1'})

    @patch.object(status, 'urlopen', side_effect=OSError('offline'))
    def test_unreachable_game(self, request):
        self.assertEqual(status.game_status(), {'online': False})

    @patch.object(status, 'urlopen', return_value=FakeResponse())
    def test_results_are_cached(self, request):
        status.game_status()
        status.game_status()
        self.assertEqual(request.call_count, 1)

    @patch.object(status, 'urlopen', return_value=FakeResponse())
    @patch.object(status, 'monotonic', side_effect=[100, 100, 131, 131])
    def test_cache_refreshes_after_interval(self, clock, request):
        status.game_status()
        status.game_status()
        self.assertEqual(request.call_count, 2)


if __name__ == '__main__':
    unittest.main()
