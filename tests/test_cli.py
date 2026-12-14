import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DEMO = ROOT / 'data' / 'demo_words.txt'


class FilterTests(unittest.TestCase):
    def run_filter(self, *arguments, input_text=None):
        return subprocess.run(
            [EXECUTABLE, *map(str, arguments)], input=input_text,
            capture_output=True, encoding='utf-8', timeout=10,
        )

    def compare(self, run, expected):
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(run.stderr, '')
        self.assertEqual(run.stdout, expected)

    def check_list(self, words, message, expected, *, stdin=False):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'custom.txt'
            path.write_bytes(words)
            run = self.run_filter(path, input_text=message) if stdin else self.run_filter(path, message)
            self.compare(run, expected)

    def test_proposal_demo(self):
        self.compare(self.run_filter(DEMO, 'you are so stupid and dumb'),
                     'you are so ****** and ****\nFound 2 bad words\n')

    def test_ascii_case_and_punctuation(self):
        self.compare(self.run_filter(DEMO, 'STUPID, Dumb!'),
                     '******, ****!\nFound 2 bad words\n')

    def test_substring_and_adjacent_hits(self):
        self.compare(self.run_filter(DEMO, 'hello dumbdumb'),
                     '****o ********\nFound 3 bad words\n')

    def test_suffix_outputs_and_overlapping_hits(self):
        self.check_list(b'he\nshe\nhers\naa\n', 'ushers aaaa',
                        'u***** ****\nFound 6 bad words\n')

    def test_matching_boundaries(self):
        examples = [
            ('nested', b'a\naa\naaa\n', 'aaaa', '****', 9),
            ('overlap', b'ab\nbc\n', 'abc', '***', 2),
            ('suffix', b'he\nshe\nhers\n', 'ushers', 'u*****', 3),
            ('mixed case and digits', b'abc\n', 'ABc123abc', '***123***', 2),
            ('punctuation break', b'abc\n', 'ab.c', 'ab.c', 0),
            ('adjacent matches', b'ab\n', 'abab', '****', 2),
            ('input shorter than pattern', b'abcdef\n', 'abc', 'abc', 0),
        ]
        for label, words, original, masked, count in examples:
            with self.subTest(case=label):
                self.check_list(words, original, f'{masked}\nFound {count} bad words\n')

    def test_lines_do_not_join(self):
        self.check_list(b'ab\n', 'a\nb\n', 'a\nFound 0 bad words\nb\nFound 0 bad words\n', stdin=True)

    def test_missing_trailing_newline(self):
        self.check_list(b'ab', 'ab', '**\nFound 1 bad word\n', stdin=True)

    def test_nonletters_and_utf8_are_preserved(self):
        original = 'st*pid s t u p i d stéupid'
        result = self.run_filter(DEMO, input_text=f'{original}\n你好 DUMB🙂\n')
        self.compare(result, f'{original}\nFound 0 bad words\n你好 ****🙂\nFound 1 bad word\n')

    def test_blank_and_no_match(self):
        result = self.run_filter(DEMO, input_text='\na nice day\n')
        self.compare(result, '\nFound 0 bad words\na nice day\nFound 0 bad words\n')

    def test_dictionary_bom_crlf_and_whitespace(self):
        self.check_list(b'\xef\xbb\xbf  DUMB \r\n\r\n', 'dumb',
                        '****\nFound 1 bad word\n')

    def test_bad_dictionaries_fail(self):
        examples = [
            ('duplicate', b'dumb\nDUMB\n', 'duplicate word'),
            ('punctuation', b'du-mb\n', 'ASCII letters'),
            ('non-ASCII letters', 'café\n'.encode('utf-8'), 'ASCII letters'),
            ('empty', b'\n', 'empty'),
        ]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'bad.txt'
            for label, content, error in examples:
                with self.subTest(case=label):
                    path.write_bytes(content)
                    result = self.run_filter(path, 'dumb')
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(error, result.stderr)
                    self.assertEqual(result.stdout, '')

    def test_missing_dictionary_fails(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.run_filter(Path(folder) / 'absent.txt', 'dumb')
            self.assertEqual(result.returncode, 1)
            self.assertIn('cannot open word list', result.stderr)

    def test_invalid_argument_counts(self):
        for arguments in [(), (DEMO, 'a message', 'extra argument')]:
            with self.subTest(count=len(arguments)):
                result = self.run_filter(*arguments)
                self.assertEqual(result.returncode, 2)
                self.assertIn('Usage:', result.stderr)
                self.assertEqual(result.stdout, '')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: python tests/test_cli.py PATH_TO_EXECUTABLE')
    EXECUTABLE = Path(sys.argv.pop()).resolve()
    unittest.main()
