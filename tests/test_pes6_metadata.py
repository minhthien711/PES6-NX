"""Unit tests for PES6 Windows registry export formatting."""

import unittest

from tools.export_pes6_metadata import format_pes6_reg, quote_reg_sz


class ExportPes6MetadataTests(unittest.TestCase):
    def test_quote_escapes_backslash_and_quotes(self):
        self.assertEqual(quote_reg_sz(r'A\B"C'), r'A\\B\"C')

    def test_format_pes6_reg_emits_wine_v2_strings_and_dwords(self):
        text = format_pes6_reg({'code': 'TEST-0000'}, {'lang_e': 1, 'lang_v': 1, 'lang_g': 0})
        self.assertIn('WINE REGISTRY Version 2\n', text)
        self.assertIn(r'[Software\\KONAMIPES6\\PES6]' + '\n', text)
        self.assertIn('"code"="TEST-0000"\n', text)
        self.assertIn('"lang_e"=dword:00000001\n', text)
        self.assertIn('"lang_v"=dword:00000001\n', text)
        self.assertIn('"lang_g"=dword:00000000\n', text)


if __name__ == '__main__':
    unittest.main()
