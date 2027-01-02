"""Check host UI translation coverage without game files or external packages."""
import ast
from collections import Counter
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
LITERAL = r'"(?:\\.|[^"\\])*"'


def literals(text):
    return [ast.literal_eval(value) for value in re.findall(LITERAL, text)]


class SettingsLocaleTest(unittest.TestCase):
    def test_catalog_and_visible_labels(self):
        catalog = (ROOT / "runtime/settings_locale.h").read_text(encoding="utf-8")
        ko, es = catalog.split("// language: 0 English")
        def entries(block):
            pairs = [tuple(literals(value)) for value in re.findall(
                r'\{\s*' + LITERAL + r'\s*,\s*' + LITERAL + r'\s*\}', block)]
            self.assertTrue(pairs)
            self.assertFalse([key for key, count in Counter(k for k, _ in pairs).items() if count > 1])
            self.assertTrue(all(k.strip() and v.strip() for k, v in pairs))
            self.assertNotIn(chr(0xfffd), block)
            return dict(pairs)
        korean, translations = entries(ko), entries(es)
        keys = korean.keys() & translations.keys()
        self.assertEqual(translations["Misc"], "Varios")
        self.assertEqual(translations["Hunter"], "Cazador")
        self.assertEqual(translations["Reset this tab"], "Restablecer esta pestaña")

        source = (ROOT / "runtime/settings_panel.cpp").read_text(encoding="utf-8")
        source = re.sub(r'//[^\n]*|/\*.*?\*/', '', source, flags=re.S)
        # INI keys looked up in the settings table (ini("Mode"), lo("FPS")...) are not shown
        source = re.sub(r'\b(?:ini|cold|lo|hi)\(' + LITERAL + r'\)', '', source)
        # Join adjacent C++ literals and omit internal binding keys and the INI prefix comparison.
        source = re.sub(r'"\s*\n\s*"', '', source)
        source = re.sub(r'pad_ini_keys\[PAD_BINDS\] = \{[^}]+\}', '', source)
        source = source.replace('line.compare(0, 9, "Default: ")', '')
        unchanged = {"English", "Español", "Xbox", "Switch", "PlayStation",
                     "FSR", "MSAA", "FXAA", "Discord", "Settings##main", "Settings##dropdown",
                     "MHXX RECOMP", "Paperlogy", "   [%s] %s", "G", "O",
                     "LB", "RB", "LS", "RS", "LT", "RT", "L1", "L2", "L3", "R1", "R2", "R3",
                     "A", "B", "X", "Y", "L", "R", "ZL", "ZR"}  # (the Switch buttons' keybinds)
        visible = {text for text in literals(source) if text and not re.search("[가-힣]", text) and
                   (text[0].isupper() or " " in text) and any(c.isalpha() for c in text)}
        self.assertFalse(visible - set(keys) - unchanged,
                         f"Untranslated UI labels: {sorted(visible - set(keys) - unchanged)}")

        # notices on screen (runtime/net/ldn.c: UI_TEXT("..."))
        notices = literals(" ".join(re.findall(r'UI_TEXT\((' + LITERAL + r')\)',
                                               (ROOT / "runtime/net/ldn.c").read_text(encoding="utf-8"))))
        self.assertTrue(notices)
        self.assertFalse(set(notices) - set(keys), f"Untranslated notices: {sorted(set(notices) - set(keys))}")

        errors = (ROOT / "runtime/config_store.c").read_text(encoding="utf-8")
        messages = [literals(value)[-1] for value in re.findall(
            r'fail\([^;]*?' + LITERAL + r'\)', errors)]
        # the settings table's messages (runtime/config.c g_settings)
        table = (ROOT / "runtime/config.c").read_text(encoding="utf-8")
        messages += [literals(value)[0] for value in re.findall(r'#define ERR_\w+ +(' + LITERAL + ')', table)]
        self.assertTrue(messages)
        self.assertFalse(set(messages) - set(keys))


if __name__ == "__main__":
    unittest.main()
