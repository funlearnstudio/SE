# SE 0.10.1

Native scientific and AI runtime expansion, with 199 native API entries across numeric (51), ai (52), ml (13), tensor (19), autograd (46), device (11) and stats (7), including previously existing entries.

- C++ numeric arrays, statistical operations, KNN, K-means, and regression.
- CPU reverse-mode automatic differentiation for scalars and shaped tensors; differentiable linear layers, batched NCHW convolution, pooling, RNN/LSTM sequences, attention and a Transformer encoder block.
- Metal and CUDA driver backends for persistent FP32 GPU buffers, uploads/downloads, and rank-2 matrix multiplication; no silent CPU fallback.
- VS Code completions and complete API reference: docs/native-ai.md.
- Development validation passed Linux x64, macOS ARM64 and Windows x64 CPU and gradient tests; Metal GPU buffer and tensor multiplication passed on macOS. CUDA hardware was unavailable and hardware execution remains unverified.

The selfhost compiler remains suspended and unmodified. CPU autodiff and neural training, GPU matrix multiplication only; not full PyTorch compatibility. The release workflow verifies scientific and training smoke tests on every packaged platform.
