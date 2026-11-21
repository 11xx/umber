#!/usr/bin/env python3
"""Fail-closed static and behavioral safety checks for shaders/pinned-slangc and web/pinned.

Both fetchers must never remove or overwrite any existing path. The static parser rejects any
unrecognized shell construct, non-literal command name, destructive command, clobbering
redirection, uppercase assignment, or non-exclusive/unrestricted inline Python call.
"""
import ast
import hashlib
import io
import os
import re
import subprocess
import tarfile
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FETCHER = ROOT / "shaders/pinned-slangc"
WEB_FETCHER = ROOT / "web/pinned"

QUIET = {
    "cat", "chmod", "cut", "dirname", "echo", "exit", "false", "mkdir",
    "mktemp", "realpath", "return", "sha256sum", "stat", "true", "umask", "uname",
}
RESERVED_NEXT = {"if", "then", "elif", "else", "fi", "!", "{", "}", "do", "done"}
REFUSED_WORDS = {"while", "until", "select", "coproc", "function", "time"}
TERMINATORS = {"\n", ";", "&&", "||", "|", "&", ";;", ")", "("}
REDIRECTIONS = {"<", ">", ">&", "<&", ">>", ">|", "<>", "&>", "&>>", "<<", "<<<", "<<-"}
SAFE_REDIRECTIONS = {"<", ">", ">&", "<&"}


class Refused(Exception):
    pass


class Word:
    def __init__(self):
        self.text = ""
        self.raw = ""
        self.literal = True
        self.quoted_only = True
        self.scripts = []


class Lexer:
    def __init__(self, text):
        self.s = text
        self.i = 0

    def peek(self, n=1):
        return self.s[self.i : self.i + n]

    def tokens(self, closing=None):
        out = []
        depth = 0
        while True:
            c = self.peek()
            if c == "":
                if closing:
                    raise Refused("a command substitution is not closed")
                return out
            if c in " \t":
                self.i += 1
            elif self.peek(2) == "\\\n":
                self.i += 2
            elif c == "#":
                while self.peek() not in ("", "\n"):
                    self.i += 1
            elif closing and c == ")" and depth == 0:
                self.i += 1
                return out
            else:
                op = self.operator()
                if op is not None:
                    if op in ("<(", ">("):
                        raise Refused("process substitution")
                    if op in ("<<", "<<-"):
                        raise Refused("here-document")
                    depth += (op == "(") - (op == ")")
                    out.append(op)
                else:
                    out.append(self.word())

    def operator(self):
        m = re.match(r"(\d*)(&>>|&>|<<<|<<-|<<|>>|>\||<>|>&|<&|[<>]\(|[<>])", self.s[self.i :])
        if m:
            self.i += m.end()
            return m.group(2)
        for op in (";;", "&&", "||", ";", "|", "&", "(", ")", "\n"):
            if self.s.startswith(op, self.i):
                self.i += len(op)
                return op
        return None

    def word(self):
        w = Word()
        start = self.i
        while True:
            c = self.peek()
            if c == "" or c in " \t\n;&|()<>":
                w.raw = self.s[start : self.i]
                return w
            if c == "\\":
                w.text += self.s[self.i + 1 : self.i + 2]
                w.quoted_only = False
                self.i += 2
            elif c == "'":
                end = self.s.index("'", self.i + 1)
                w.text += self.s[self.i + 1 : end]
                self.i = end + 1
            elif c == '"':
                self.i += 1
                self.double(w)
            elif c == "`":
                raise Refused("a backquoted command")
            elif c == "$":
                self.dollar(w, quoted=False)
            else:
                w.text += c
                w.quoted_only = False
                self.i += 1

    def double(self, w):
        while True:
            c = self.peek()
            if c == "":
                raise Refused("a double quote is not closed")
            if c == '"':
                self.i += 1
                return
            if c == "\\":
                w.text += self.s[self.i + 1 : self.i + 2]
                self.i += 2
            elif c == "`":
                raise Refused("a backquoted command")
            elif c == "$":
                self.dollar(w, quoted=True)
            else:
                w.text += c
                self.i += 1

    def dollar(self, w, quoted):
        w.literal = False
        if not quoted:
            w.quoted_only = False
        nxt = self.s[self.i + 1 : self.i + 3]
        if nxt.startswith("(("):
            raise Refused("arithmetic expansion")
        if nxt.startswith("("):
            self.i += 2
            w.scripts.append(self.tokens(closing=")"))
        elif nxt.startswith("{"):
            self.i += 2
            self.brace(w)
        elif nxt.startswith("'") or nxt.startswith('"'):
            raise Refused("a $-quoted string")
        else:
            m = re.match(r"[A-Za-z_][A-Za-z0-9_]*|[0-9@*#?$!-]", self.s[self.i + 1 :])
            if not m:
                raise Refused(f"a bare $ at {self.i}")
            self.i += 1 + m.end()

    def brace(self, w):
        while True:
            c = self.peek()
            if c == "":
                raise Refused("a ${ is not closed")
            if c == "}":
                self.i += 1
                return
            if c == "\\":
                self.i += 2
            elif c == "'":
                self.i = self.s.index("'", self.i + 1) + 1
            elif c == '"':
                self.i += 1
                self.double(Word())
            elif c == "`":
                raise Refused("a backquoted command")
            elif c == "$":
                inner = Word()
                self.dollar(inner, quoted=True)
                w.scripts += inner.scripts
            else:
                self.i += 1


PYTHON_CALLS = {
    "urllib.request.urlopen", "open", "out.write", "shutil.copyfileobj", "ctypes.CDLL",
    "libc.renameat2", "os.fsencode", "os.strerror", "ctypes.get_errno", "sys.exit", "len",
    "zipfile.ZipFile", "z.infolist", "z.open", "src.read", "info.is_dir",
    "info.filename.startswith", "info.filename.split", "os.path.join", "os.path.dirname",
    "os.makedirs", "os.chmod",
}
PYTHON_BINDINGS = {
    "libc": "ctypes.CDLL",
    "out": "open",
    "z": "zipfile.ZipFile",
    "info": "z.infolist",
    "src": "z.open",
}


def python_problems(program):
    roots = {name.split(".")[0] for name in PYTHON_CALLS}

    def dotted(node):
        if isinstance(node, ast.Name):
            return node.id
        if isinstance(node, ast.Attribute):
            inner = dotted(node.value)
            return inner and f"{inner}.{node.attr}"
        return None

    problems = []
    tree = ast.parse(program)

    def bound(targets, value):
        return [
            t
            for t in targets
            if isinstance(t, ast.Name) and isinstance(value, ast.Call) and PYTHON_BINDINGS.get(t.id) == dotted(value.func)
        ]

    sanctioned = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Assign):
            sanctioned |= {id(t) for t in bound(node.targets, node.value)}
        elif isinstance(node, ast.withitem):
            sanctioned |= {id(t) for t in bound([node.optional_vars], node.context_expr)}
        elif isinstance(node, ast.For):
            sanctioned |= {id(t) for t in bound([node.target], node.iter)}

    for node in ast.walk(tree):
        if isinstance(node, ast.Call):
            name = dotted(node.func)
            if name not in PYTHON_CALLS:
                problems.append(f"python calls {name or ast.unparse(node.func)}")
            elif name == "open":
                mode = node.args[1] if len(node.args) > 1 else None
                if not (isinstance(mode, ast.Constant) and isinstance(mode.value, str) and "x" in mode.value):
                    problems.append("python opens a file other than exclusively")
            elif name in ("zipfile.ZipFile", "z.open") and (len(node.args) != 1 or node.keywords):
                problems.append(f"python calls {name} other than on one argument, to read")
            elif name == "libc.renameat2":
                flags = node.args[4] if len(node.args) == 5 else None
                if not (isinstance(flags, ast.Constant) and flags.value == 1):
                    problems.append("python renames with flags other than RENAME_NOREPLACE alone")
        elif isinstance(
            node,
            (ast.Delete, ast.ImportFrom, ast.FunctionDef, ast.AsyncFunctionDef, ast.Lambda,
             ast.ClassDef, ast.Global, ast.Nonlocal, ast.Match),
        ):
            problems.append(f"python uses {type(node).__name__}")
        elif isinstance(node, ast.Import):
            problems += [f"python imports {a.name} as {a.asname}" for a in node.names if a.asname]
        elif isinstance(node, (ast.Attribute, ast.Subscript)) and not isinstance(node.ctx, ast.Load):
            problems.append(f"python assigns to {ast.unparse(node)}")
        elif isinstance(node, ast.Name) and not isinstance(node.ctx, ast.Load) and node.id in roots and id(node) not in sanctioned:
            problems.append(f"python rebinds {node.id}")
        elif isinstance(node, ast.ExceptHandler) and node.name in roots:
            problems.append(f"python rebinds {node.name}")
    return problems


def shell_problems(text):
    try:
        tokens = Lexer(text).tokens()
    except Refused as e:
        return [f"refused construct: {e}"]
    except ValueError:
        return ["refused construct: a single quote is not closed"]
    functions = set(re.findall(r"^\s*([A-Za-z_][A-Za-z0-9_]*)\s*\(\s*\)", text, re.M))
    problems = []
    commands = []
    try:
        script_problems(tokens, functions, problems, commands)
    except Refused as e:
        problems.append(f"refused construct: {e}")
    first = commands[0] if commands else None
    if not (
        first
        and first[0] == "set"
        and any(a.literal and re.fullmatch(r"-[a-zA-Z]*C[a-zA-Z]*", a.text) for a in first[1])
    ):
        problems.append("the script does not set -C before anything else")
    return problems


def script_problems(tokens, functions, problems, commands):
    i = 0
    at_command = True
    while i < len(tokens):
        t = tokens[i]
        if isinstance(t, str):
            if t in REDIRECTIONS:
                raise Refused(f"a redirection {t!r} before any command")
            at_command = True
            i += 1
            continue
        if not at_command:
            raise Refused(f"a word {t.text!r} out of place")
        if t.literal and t.text in REFUSED_WORDS:
            raise Refused(t.text)
        if t.literal and t.text in RESERVED_NEXT:
            i += 1
            continue
        if t.literal and t.text == "[[":
            i += 1
            while not (isinstance(tokens[i], Word) and tokens[i].literal and tokens[i].text == "]]"):
                if isinstance(tokens[i], Word):
                    for script in tokens[i].scripts:
                        script_problems(script, functions, problems, commands)
                i += 1
            i += 1
            at_command = False
            continue
        if t.literal and t.text == "case":
            i = case(tokens, i, functions, problems, commands)
            continue
        if t.literal and t.text == "for":
            i += 3
            if not (isinstance(tokens[i - 1], Word) and tokens[i - 1].text == "in"):
                raise Refused("a for without in")
            if not re.fullmatch(r"[a-z_][a-z0-9_]*", tokens[i - 2].raw):
                problems.append(f"a for that sets {tokens[i - 2].raw}, not a lowercase name")
            while isinstance(tokens[i], Word):
                for script in tokens[i].scripts:
                    script_problems(script, functions, problems, commands)
                i += 1
            continue
        if i + 2 < len(tokens) and tokens[i + 1] == "(" and tokens[i + 2] == ")":
            i += 3
            continue
        i = simple(tokens, i, functions, problems, commands)
        at_command = False


def case(tokens, i, functions, problems, commands):
    def words_scripts(w):
        for script in w.scripts:
            script_problems(script, functions, problems, commands)

    words_scripts(tokens[i + 1])
    if not (isinstance(tokens[i + 2], Word) and tokens[i + 2].text == "in"):
        raise Refused("a case without in")
    i += 3
    while True:
        while tokens[i] == "\n":
            i += 1
        if isinstance(tokens[i], Word) and tokens[i].literal and tokens[i].text == "esac":
            return i + 1
        if tokens[i] == "(":
            i += 1
        while tokens[i] != ")":
            if isinstance(tokens[i], Word):
                words_scripts(tokens[i])
            elif tokens[i] != "|":
                raise Refused("a case pattern")
            i += 1
        i += 1
        body = []
        while tokens[i] != ";;" and not (isinstance(tokens[i], Word) and tokens[i].literal and tokens[i].text == "esac"):
            body.append(tokens[i])
            i += 1
        script_problems(body, functions, problems, commands)
        if tokens[i] == ";;":
            i += 1


def simple(tokens, i, functions, problems, commands):
    words = []
    while i < len(tokens) and tokens[i] not in TERMINATORS:
        t = tokens[i]
        if isinstance(t, str):
            if t not in SAFE_REDIRECTIONS:
                problems.append(f"a redirection {t!r} that may replace or change a file")
            i += 1
            if i >= len(tokens) or not isinstance(tokens[i], Word):
                raise Refused(f"a redirection {t!r} without a target")
            for script in tokens[i].scripts:
                script_problems(script, functions, problems, commands)
        else:
            for script in t.scripts:
                script_problems(script, functions, problems, commands)
            assignment = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\+?=", t.raw)
            if words or not assignment:
                words.append(t)
            elif not assignment.group(1).islower():
                problems.append(f"an assignment to {assignment.group(1)}, not a lowercase name")
        i += 1
    if not words:
        return i
    name = words[0]
    args = words[1:]
    if not name.literal:
        problems.append(f"a command named by an expansion: {name.raw}")
        return i
    commands.append((name.text, args))
    if name.text == "set":
        problems += [f"set {a.raw}, which may turn noclobber off" for a in args if not a.literal or a.text.startswith("+")]
    elif name.text in QUIET or name.text in functions:
        pass
    elif name.text == "tar":
        shape = [a.text if a.literal else None for a in args]
        given = [args[k] for k in (1, 3, 5) if k < len(args)]
        if not (
            (
                shape[:1] + shape[2:3] == ["-xzkf", "-C"]
                and len(args) == 4
                or shape[:1] + shape[2:3] + shape[4:5] == ["-xkf", "-C", "--strip-components=1"]
                and len(args) == 6
            )
            and all(a.quoted_only and not a.text.startswith("-") for a in given)
        ):
            problems.append(f"tar in unexpected shape: {shape}")
    elif name.text == "python3":
        if not (len(args) >= 3 and [a.text for a in args[:2]] == ["-I", "-c"] and args[0].literal and args[1].literal and args[2].literal):
            problems.append("python3 other than as python3 -I -c PROGRAM")
        else:
            problems += python_problems(args[2].text)
    else:
        problems.append(f"a command that may remove or replace: {name.text}")
    return i


class PinnedFetchersTest(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory(prefix="umber-pinned-")
        self.addCleanup(scratch.cleanup)
        self.scratch = Path(scratch.name)
        self.text = FETCHER.read_text()

    def edited(self, old, new, text=None):
        text = self.text if text is None else text
        self.assertEqual(text.count(old), 1, f"missing expected snippet {old!r}")
        return text.replace(old, new)

    def test_static_fetchers_clean(self):
        for fetcher in (FETCHER, WEB_FETCHER):
            with self.subTest(fetcher=fetcher.name):
                self.assertEqual(shell_problems(fetcher.read_text()), [])

    def test_static_rejects_faults(self):
        publish = '  if ! publish "$staging" "$tree"; then\n'
        faults = {
            "rm": (publish, '  rm -rf -- "$staging"\n' + publish, "a command that may remove or replace: rm"),
            "indirect": (publish, '  remove=rm\n  $remove -rf -- "$staging"\n' + publish, "a command named by an expansion"),
            "trap": (publish, "  trap 'rm -rf -- \"$staging\"' EXIT\n" + publish, "a command that may remove or replace: trap"),
            "mv": (publish, '  mv -T -- "$staging" "$tree"\n' + publish, "a command that may remove or replace: mv"),
            "renameat2": (", 1) != 0", ", 0) != 0", "python renames with flags other than RENAME_NOREPLACE alone"),
            "clobber": ('>"$staging/.pinned-sha256"', '>|"$staging/.pinned-sha256"', "a redirection '>|'"),
            "noclobber": ("set -Ceuo pipefail", "set -euo pipefail", "the script does not set -C"),
            "PATH": (publish, '  PATH=$staging/bin:$PATH\n' + publish, "an assignment to PATH"),
        }
        for fetcher in (FETCHER, WEB_FETCHER):
            text = fetcher.read_text()
            for label, (old, new, wanted) in faults.items():
                with self.subTest(fetcher=fetcher.name, fault=label):
                    problems = shell_problems(self.edited(old, new, text))
                    self.assertTrue(any(p.startswith(wanted) for p in problems), (wanted, problems))

    def test_completed_run_and_digest_rejection(self):
        payload = io.BytesIO()
        with tarfile.open(fileobj=payload, mode="w:gz") as tar:
            info = tarfile.TarInfo("bin/slangc")
            body = b"#!/bin/sh\necho slangc\n"
            info.size = len(body)
            info.mode = 0o755
            tar.addfile(info, io.BytesIO(body))
        digest = hashlib.sha256(payload.getvalue()).hexdigest()
        old = re.search(r"^sha256=(\w+)$", self.text, re.M).group(1)
        fetcher = self.scratch / "fetcher"
        fetcher.write_text(self.edited(f"sha256={old}", f"sha256={digest}"))
        fetcher.chmod(0o755)
        name = f"slang-2026.22-linux-x86_64-{digest[:12]}"
        base = self.scratch / "completed"
        root = base / "tools"
        root.mkdir(parents=True)
        (root / f"{name}.tar.gz").write_bytes(payload.getvalue())
        env = {k: v for k, v in os.environ.items() if k not in ("UMBER_TOOLS", "SLANG_ARCHIVE")}
        env.update(UMBER_TOOLS=str(root), TMPDIR=str(self.scratch))
        run = subprocess.run([str(fetcher)], env=env, cwd=self.scratch, capture_output=True, text=True, timeout=60)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(run.stdout.strip(), str(root / name / "bin/slangc"))
        self.assertEqual(sorted(p.name for p in root.iterdir()), [name, f"{name}.tar.gz"])


if __name__ == "__main__":
    unittest.main()
