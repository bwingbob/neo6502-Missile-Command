import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

from strip_basic_comments import strip_comments  # noqa: E402


class StripCommentsTests(unittest.TestCase):
    def test_preserves_comment_markers_in_strings(self):
        source = 'PRINT "F4F\'s"; "https://example.test" \' note\n'
        self.assertEqual(
            strip_comments(source),
            'PRINT "F4F\'s"; "https://example.test" \n',
        )

    def test_preserves_numbered_and_unnumbered_comment_lines(self):
        source = "10 ' target\n  ' auto-numbered\n20 // target too\n"
        self.assertEqual(strip_comments(source), "10 //\n  //\n20 //\n")

    def test_strips_both_comment_styles_and_preserves_line_endings(self):
        source = "  LDA #9 ' left\r\nPRINT A // note\r\nPRINT B ' last"
        self.assertEqual(strip_comments(source), "  LDA #9 \r\nPRINT A \r\nPRINT B ")

    def test_preserves_tokenizer_directives(self):
        source = '#define MESSAGE "It\'s // intact"\n'
        self.assertEqual(strip_comments(source), source)


if __name__ == "__main__":
    unittest.main()
