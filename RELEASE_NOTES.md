# SE 0.10.0

Scientific standard library preview: 35 new CPU runtime functions across clock, algorithm, stats, data, ai and tensor. See docs/scientific-stdlib.md. Existing AI chat, data and nested-list tensor APIs are retained. Native tensor map operations use tensor_shape, tensor_add and tensor_matmul.

The experimental selfhost backend is suspended and no longer packaged. Use run/build/check or crun/cbuild/ccheck. Source is retained.

Limitations: no autograd, GPU or broadcasting. Full regression testing has not been performed.
