# SE 0.10.2

- Add `break` and `continue` for `for`, `while`, and `repeat` on the C++ backend (interpreter, native build, browser code generation).
- Reject loop-control statements outside loops and across function/event boundaries.
- Add loop-control regression tests and example, syntax documentation, and VS Code 0.11.1 keyword highlighting/completions.
- Self-hosted compiler remains unchanged and disabled in the CLI.
