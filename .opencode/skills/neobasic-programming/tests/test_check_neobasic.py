import sys
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(SCRIPTS))

from check_neobasic import DEFAULT_MAKEBASIC, check_source  # noqa: E402


class CheckNeoBasicTests(unittest.TestCase):
    def test_clean_program_has_no_findings(self):
        source = """\
proc draw()
    cursor 0,0
    print "Hello"
endproc

call draw()
end
"""
        self.assertEqual(check_source(source, DEFAULT_MAKEBASIC), [])

    def test_bad_program_is_flagged(self):
        source = """\
call Show.Title
if file("HIGS") then open "HIGS" for input as #1:get #1,1,s$:close #1
end if
"""
        messages = "\n".join(message for _, message in check_source(source, DEFAULT_MAKEBASIC))
        self.assertIn("procedure definitions and calls require ()", messages)
        self.assertIn("'file(...)': use 'exists(file$)'", messages)
        self.assertIn("Visual Basic file I/O", messages)
        self.assertIn("'get #n': use 'input #n,var'", messages)
        self.assertIn("'end if': use 'endif'", messages)


if __name__ == "__main__":
    unittest.main()
