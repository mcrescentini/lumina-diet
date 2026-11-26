# Diet Lumina

Ottimizzazione di foto e video senza perdita di qualità visibile, con conversione HEIC → JPG.
macOS · Windows · Linux.

- Motore: C++20 (`core/`), API C in `core/include/dlumina/dlumina.h`
- App, agente, CLI: Go (`go/`, `cmd/`), interfaccia Wails (`app/`)
- Roadmap: [`roadmaps/ROADMAP.md`](roadmaps/ROADMAP.md) · Decisioni: [`roadmaps/DECISIONS.md`](roadmaps/DECISIONS.md)

## Compilare (macOS)

```sh
brew install cmake ninja highway little-cms2 googletest jpeg-turbo libheif
git submodule update --init third_party/jpegli
git -C third_party/jpegli submodule update --init --depth 1 third_party/libjpeg-turbo
make test        # motore C++ + test Go
make go          # CLI in build/bin/
./build/bin/dlumina --version
```
