# Instructions for AI assistants

- Run `./check` before you say that something works. CI runs the same script.
- A wrong match is the worst fault that notre can have. Mend it before anything else, and keep the
  pattern as a test. Right is what PCRE2 says when `.` matches line ends too and `$` only the very
  end.
- notre stays compatible with CTRE 3.11.0, from which it was made: the same names, options and
  syntax, and the same answers wherever CTRE's are right. `compat/` has its header and namespace, and
  `tests/ctre/` its own tests. Never change those.
- The credit to CTRE and its author stays in `NOTICE`, in the README and in `conanfile.py`.
- No pattern may take all of a computer's time or memory while it compiles. The work has to grow
  with the length of a pattern, never with a power of it. `tools/bombs.py COMPILER` tries the worst
  ones.
- `\p{...}` and `(?i)` know the version of Unicode that PCRE2 has. `tools/unicode_data.py 17.0.0`
  makes the tables from Unicode's files.
- Tests run with GoogleTest. A `CHECK(...)` has to hold while compiling, and once more when it runs.
  What can only run is a `TEST` like any other.
- Break new code on purpose, and see that a test notices.
- Change the README when what a user sees changes. `tools/readme_code.py` runs all of its code.

## Commits

- Hooks check each commit. When one is refused, read every line of the list, mend the message or
  the code, and commit again. Never use `--no-verify`.
- Write `area: do x` as the subject, at most 75 characters. Then say why the change is made, and
  after that what it does, wrapped at 72.
- Write for a reader who has this repository and nothing else. Name no step of a plan, no file that
  git does not track, and nothing that was said in a conversation.
- One logical change to a commit. Do not add a `Signed-off-by` line.
- End with `Co-Authored-By: <your model and version> <noreply@your-maker>`. Name the model, not the
  tool that runs it.
