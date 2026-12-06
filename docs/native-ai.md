# Native scientific and AI runtime

This development version extends the C++ runtime only. The SE-written compiler remains suspended. APIs use CPU Num (double) unless explicitly transferred to a GPU; GPU buffers and shaped tensors store FP32. No Python, CUDA toolkit, or PyTorch installation is required for the native CPU operations.

## Examples

Run the included regression programs:
```sh
se crun examples/scientific_preview.se
se crun examples/native_ai_smoke.se
se crun examples/native_ai_training.se
```

SE function syntax: assign list literals to variables before passing them. Fallible operations use `try`.

### Differentiable training
```se
use autograd

dims = [1]
initial = [3]
x = try autograd.tensor initial dims
squared = try autograd.tensor_multiply x x
loss = try autograd.tensor_sum squared
try autograd.backward loss
say try autograd.tensor_grad x
x = try autograd.tensor_step x 0.1
say try autograd.tensor_values x
```
Expected gradient: [6]; updated value: [2.4] (subject to floating-point representation).

### Metal GPU tensors
```se
use device
use tensor

if device.available "metal"
    gpu = try device.open "metal"
    dims = [2, 2]
    values = [1, 2, 3, 4]
    host = try tensor.make values dims
    a = try tensor.to host gpu
    c = try tensor.gpu_matmul a a
    answer = try tensor.from_device c
    say try tensor.flatten answer
    try tensor.gpu_free c
    try tensor.gpu_free a
```
Expected [7,10,15,22]. On supported NVIDIA Windows/Linux hosts replace metal with cuda. CUDA loads the installed NVIDIA driver and JIT-compiles PTX; Metal uses the system framework and MSL. Both use real device allocations and dispatch GPU kernels. Operations never silently fall back to CPU. Device availability includes successful backend initialization, and returns false for an unavailable or unsupported backend.

## Layout and semantics

- CPU tensor: Map containing shape (Int list) and data (flat row-major numeric list). GPU tensor and autograd tensor: opaque native handles.
- `tensor.to` takes a CPU tensor and an open GPU device; `tensor.from_device` downloads. `tensor.gpu_matmul` only supports rank-2 matrices on the same device. No automatic device dispatch or GPU autodiff. The simple GPU matmul is not a vendor-optimized BLAS.
- Raw device buffers: allocate, upload, write, zero, download, size, free, matmul. Sizes are element counts, not bytes. Manual free invalidates all aliases to that handle; otherwise RAII frees allocations when the last reference disappears. Device lifetime extends through its buffers. GPU backend assumes one host thread and device 0/default device. A CUDA installation with an accessible NVIDIA driver is required for CUDA. Metal needs a usable Metal GPU.
- Autograd: scalar and tensor reverse-mode DAG; `backward` takes a scalar loss and resets gradients of reachable nodes before propagating. `tensor_grad` and `tensor_values` return flat lists. `tensor_step` performs an SGD update and returns a new leaf tensor; `tensor_detach` breaks graph history. Equal-shape elementwise operations (no broadcasting), rank-2 matrix multiply, activations, linear projection, NCHW convolution/pooling, RNN/LSTM sequences, attention and one encoder block have differentiable implementations. The graph is designed for small CPU workloads (100,000 elements, operation-specific limits around one million edges/work units, recurrent sequences up to 512 steps). No higher-order derivatives or automatic optimizer parameter tracking.
- Conv: NCHW input, weights OIHW, stride and zero padding. Operation is cross-correlation, matching common deep learning convention. Bias is one value per output channel. Pooling uses square kernels, no padding; ties route max-pool gradients to the first maximum.
- RNN/LSTM: single sequence [time,input], weights [out,in]; LSTM gates i,f,g,o, separate hidden/cell states. No batch/packed sequences.
- Attention: projected Q,K,V [tokens,features], equal-width heads, optional causal masking; Transformer encoder is one post-normalized block with self-attention, residuals, GELU feed-forward network, and layer norm without learned affine scale/shift. It is not a full pretrained model, decoder or tokenizer.
- ML: Euclidean KNN, deterministic tie breaking, Lloyd K-means with seeded initial centers and fixed maximum iterations; empty clusters retain their prior center. Regression metrics require valid finite inputs.
- Numeric: vector operations require equal lengths; numeric comparison/sort uses double, so exact integers above 2^53 are not guaranteed. No generalized multidimensional broadcasting, FFT, sparse tensors, BLAS/LAPACK or PyTorch compatibility.
- Random seeds are reproducible for the same implementation/toolchain, not guaranteed identical across all C++ standard libraries.

## API inventory

Names below are actual C++ runtime entries. Generic Handle/Any is checked at runtime; functions marked fallible require try. Legacy module functions are retained separately.

### numeric (51 native functions)

| Function | Arguments | Result |
|---|---|---|
| `abs` | List | List |
| `square` | List | List |
| `sqrt` | List | List |
| `cbrt` | List | List |
| `exp` | List | List |
| `expm1` | List | List |
| `log` | List | List |
| `log1p` | List | List |
| `log2` | List | List |
| `log10` | List | List |
| `sin` | List | List |
| `cos` | List | List |
| `tan` | List | List |
| `asin` | List | List |
| `acos` | List | List |
| `atan` | List | List |
| `sinh` | List | List |
| `cosh` | List | List |
| `tanh` | List | List |
| `floor` | List | List |
| `ceil` | List | List |
| `round` | List | List |
| `trunc` | List | List |
| `reciprocal` | List | List |
| `sign` | List | List |
| `degrees` | List | List |
| `radians` | List | List |
| `add` | List, List | List |
| `subtract` | List, List | List |
| `multiply` | List, List | List |
| `divide` | List, List | List |
| `power` | List, List | List |
| `minimum` | List, List | List |
| `maximum` | List, List | List |
| `hypot` | List, List | List |
| `sum` | List | Num |
| `prod` | List | Num |
| `cumsum` | List | List |
| `cumprod` | List | List |
| `dot` | List, List | Num |
| `outer` | List, List | List |
| `sort` | List | List |
| `argsort` | List | List |
| `unique` | List | List |
| `linspace` | Num, Num, Int | List |
| `arange` | Num, Num, Num | List |
| `clip` | List, Num, Num | List |
| `norm` | List | Num |
| `trapz` | List, List | Num |
| `interp` | List, List, Num | Num |
| `diff` | List | List |

### ai (52 native functions)

| Function | Arguments | Result |
|---|---|---|
| `conv2d_nchw` | Map, Map, List, Int, Int | Map |
| `conv2d_nchw_backward` | Map, Map, Map, Int, Int | Map |
| `multihead_attention` | List, List, List, Int, Bool | List |
| `transformer_encoder` | List, List, List, List, List, List, List, List, List, Int, Num | List |
| `lstm_sequence` | List, List, List, List, List, List | Map |
| `embedding_lookup` | List, List | List |
| `one_hot` | List, Int | List |
| `binary_cross_entropy_logits` | List, List | Num |
| `bce_backward` | List, List | List |
| `clip_grad_norm` | List, Num | List |
| `momentum` | List, List, List, Num, Num | Map |
| `rmsprop` | List, List, List, Num, Num, Num | Map |
| `cosine_similarity` | List, List | Num |
| `elu` | List | List |
| `silu` | List | List |
| `hard_sigmoid` | List | List |
| `hard_tanh` | List | List |
| `log_sigmoid` | List | List |
| `rnn_step` | List, List, List, List, List | List |
| `rnn_sequence` | List, List, List, List, List | List |
| `lstm_step` | List, List, List, List, List, List | Map |
| `attention` | List, List, List, Bool | List |
| `positional_encoding` | Int, Int | List |
| `max_pool2d_backward` | List, List, Int, Int | List |
| `avg_pool2d_backward` | List, List, Int, Int | List |
| `conv2d_backward` | List, List, List, Int, Int | Map |
| `cross_entropy_backward` | List, Int | List |
| `leaky_relu` | List, Num | List |
| `gelu` | List | List |
| `softplus` | List | List |
| `layer_norm` | List, Num | List |
| `dropout` | List, Num, Int | List |
| `relu_backward` | List, List | List |
| `tanh_backward` | List, List | List |
| `sigmoid_backward` | List, List | List |
| `mse_backward` | List, List | List |
| `adam` | List, List, List, List, Int, Num, Num, Num, Num | Map |
| `conv2d` | List, List, Int, Int | List |
| `max_pool2d` | List, Int, Int | List |
| `avg_pool2d` | List, Int, Int | List |
| `relu_list` | List | List |
| `tanh_list` | List | List |
| `sigmoid_list` | List | List |
| `cross_entropy` | List, Int | Num |
| `sgd` | List, List, Num | List |
| `dense_backward` | List, List, List | Map |
| `relu` | Num | Num |
| `sigmoid` | Num | Num |
| `tanh` | Num | Num |
| `softmax` | List | List |
| `mse` | List, List | Num |
| `dense` | List, List, List | List |

### ml (13 native functions)

| Function | Arguments | Result |
|---|---|---|
| `kmeans` | List, Int, Int, Int | Map |
| `confusion_matrix` | List, List, Int | List |
| `knn_classify` | List, List, List, Int | Int |
| `knn_regression` | List, List, List, Int | Num |
| `accuracy` | List, List | Num |
| `linear_regression` | List, List | Map |
| `predict` | Map, Num | Num |
| `predict_many` | Map, List | List |
| `correlation` | List, List | Num |
| `covariance` | List, List | Num |
| `r2` | List, List | Num |
| `mae` | List, List | Num |
| `rmse` | List, List | Num |

### tensor (19 native functions)

| Function | Arguments | Result |
|---|---|---|
| `to` | Map, Handle/Any | Handle/Any |
| `from_device` | Handle/Any | Map |
| `gpu_matmul` | Handle/Any, Handle/Any | Handle/Any |
| `gpu_shape` | Handle/Any | List |
| `gpu_free` | Handle/Any | None |
| `scale` | Map, Num | Map |
| `mean` | Map | Num |
| `transpose` | Map | Map |
| `randn` | List, Int | Map |
| `zeros` | List | Map |
| `ones` | List | Map |
| `make` | List, List | Map |
| `tensor_shape` | Map | List |
| `flatten` | Map | List |
| `reshape` | Map, List | Map |
| `tensor_add` | Map, Map | Map |
| `multiply` | Map, Map | Map |
| `sum` | Map | Num |
| `tensor_matmul` | Map, Map | Map |

### autograd (46 native functions)

| Function | Arguments | Result |
|---|---|---|
| `linear` | Handle/Any, Handle/Any, Handle/Any | Handle/Any |
| `conv2d` | Handle/Any, Handle/Any, Handle/Any, Int, Int | Handle/Any |
| `max_pool2d` | Handle/Any, Int, Int | Handle/Any |
| `avg_pool2d` | Handle/Any, Int, Int | Handle/Any |
| `rnn_sequence` | Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any | Handle/Any |
| `lstm_sequence` | Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any | Map |
| `attention` | Handle/Any, Handle/Any, Handle/Any, Int, Bool | Handle/Any |
| `transformer_encoder` | Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Handle/Any, Int, Num | Handle/Any |
| `mse` | Handle/Any, Handle/Any | Handle/Any |
| `cross_entropy` | Handle/Any, Int | Handle/Any |
| `tensor_reshape` | Handle/Any, List | Handle/Any |
| `tensor_row` | Handle/Any, Int | Handle/Any |
| `tensor_step` | Handle/Any, Num | Handle/Any |
| `tensor_detach` | Handle/Any | Handle/Any |
| `tensor` | List, List | Handle/Any |
| `tensor_shape` | Handle/Any | List |
| `tensor_values` | Handle/Any | List |
| `tensor_grad` | Handle/Any | List |
| `tensor_sum` | Handle/Any | Handle/Any |
| `tensor_mean` | Handle/Any | Handle/Any |
| `tensor_matmul` | Handle/Any, Handle/Any | Handle/Any |
| `tensor_add` | Handle/Any, Handle/Any | Handle/Any |
| `tensor_subtract` | Handle/Any, Handle/Any | Handle/Any |
| `tensor_multiply` | Handle/Any, Handle/Any | Handle/Any |
| `tensor_divide` | Handle/Any, Handle/Any | Handle/Any |
| `tensor_relu` | Handle/Any | Handle/Any |
| `tensor_tanh` | Handle/Any | Handle/Any |
| `tensor_sigmoid` | Handle/Any | Handle/Any |
| `tensor_exp` | Handle/Any | Handle/Any |
| `variable` | Num | Handle/Any |
| `value` | Handle/Any | Num |
| `grad` | Handle/Any | Num |
| `backward` | Handle/Any | None |
| `detach` | Handle/Any | Handle/Any |
| `add` | Handle/Any, Handle/Any | Handle/Any |
| `subtract` | Handle/Any, Handle/Any | Handle/Any |
| `multiply` | Handle/Any, Handle/Any | Handle/Any |
| `divide` | Handle/Any, Handle/Any | Handle/Any |
| `exp` | Handle/Any | Handle/Any |
| `log` | Handle/Any | Handle/Any |
| `tanh` | Handle/Any | Handle/Any |
| `relu` | Handle/Any | Handle/Any |
| `sin` | Handle/Any | Handle/Any |
| `cos` | Handle/Any | Handle/Any |
| `square` | Handle/Any | Handle/Any |
| `pow` | Handle/Any, Num | Handle/Any |

### device (11 native functions)

| Function | Arguments | Result |
|---|---|---|
| `write` | Handle/Any, List | None |
| `zero` | Handle/Any | None |
| `available` | Text | Bool |
| `open` | Text | Handle/Any |
| `name` | Handle/Any | Text |
| `allocate` | Handle/Any, Int | Handle/Any |
| `upload` | Handle/Any, List | Handle/Any |
| `download` | Handle/Any | List |
| `size` | Handle/Any | Int |
| `free` | Handle/Any | None |
| `matmul` | Handle/Any, Handle/Any, Int, Int, Int | Handle/Any |

### stats (7 native functions)

| Function | Arguments | Result |
|---|---|---|
| `quantile` | List, Num | Num |
| `zscore` | List | List |
| `mean` | List | Num |
| `median` | List | Num |
| `variance` | List | Num |
| `stddev` | List | Num |
| `normalize` | List | List |

## Key argument order

- ai.conv2d_nchw(input, weights, bias, stride, pad); ai.conv2d_nchw_backward(input, weights, upstream, stride, pad)
- autograd.tensor(flat_values, shape); autograd.linear(input_matrix, weights, bias); autograd.conv2d(input, weights, bias, stride, pad)
- ai.rnn_sequence and autograd.rnn_sequence(input, hidden, input_weights, recurrent_weights, bias)
- ai.lstm_sequence and autograd.lstm_sequence(input, hidden, cell, input_weights, recurrent_weights, bias)
- ai.multihead_attention and autograd.attention(query, key, value, heads, causal)
- ai.transformer_encoder and autograd.transformer_encoder(input, wq, wk, wv, wo, w1, b1, w2, b2, heads, epsilon)
- ml.knn_classify / knn_regression(training_matrix, targets, query, k); ml.kmeans(training_matrix, k, max_iterations, seed)
- device.matmul(buffer_a, buffer_b, rows, cols, shared_dimension); tensor.to(cpu_tensor, device); tensor.gpu_matmul(gpu_tensor_a, gpu_tensor_b)
- ai.adam(weights, gradients, first_moment, second_moment, step, lr, beta1, beta2, epsilon)
- ai.conv2d(input_matrix, kernel_matrix, stride, padding), ai.max_pool2d(input, kernel, stride).
