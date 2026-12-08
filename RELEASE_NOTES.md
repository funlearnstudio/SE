# SE 0.10.3

- Import-free `webui` page helpers and browser actions, preserving existing component syntax.
- Responsive default Web styling and merged component classes.
- Add `se web check` and Web-aware VS Code 0.11.2 highlighting, completions and diagnostics.
- Publish a single-file WebAssembly browser build of the actual C++ Web compiler, tested against the same Web examples. No native runtime or selfhost backend is included in WASM.
- Native C++ backend remains the default; selfhost remains suspended.
