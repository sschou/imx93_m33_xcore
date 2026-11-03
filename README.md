# CM33 application layers

| Layer | Path | Target |
|---|---|---|
| Application | `src/appl` | `appl` |
| Middleware | `src/middleware` | `middleware` | 
| Driver | `src/drivers` | `drivers` | 

- Each layer exposes public headers in its own `include/`; private headers sit beside the sources.
- A layer includes only from the layer below it. `src/main.c` wires the layers together.
- Adding a module: put the file in its layer and add it to that layer's `CMakeLists.txt`.
