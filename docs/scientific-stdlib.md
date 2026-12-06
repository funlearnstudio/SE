# Scientific standard library (development preview)

C++ runtime only. The experimental SE-written compiler is suspended; its source remains in the repository. Use `se crun`, `se ccheck`, or `se cbuild`. No release/version change is made by this branch.

- clock: nanos(), micros(), millis(), seconds() — monotonic time from an unspecified epoch. Subtract readings from the same process and unit; not a Unix timestamp.
- algorithm: sort(list), lower_bound(sorted_list, number), prefix_sum(list), argmax(list), argmin(list), gcd(int,int). Indices are zero-based; lower_bound returns length if no element qualifies. Numeric list operations convert values to double for comparisons/sums; exact large Int comparisons are not guaranteed.
- stats: mean, median, variance, stddev, normalize. Variance is population variance; normalize is min-max scaling, with constant input mapped to zero.
- data: unique(text_list), counts(text_list), concat(list,list), chunk(list, positive_int).
- tensor: zeros(shape), ones(shape), make(flat_data,shape), shape(tensor), flatten(tensor), reshape(tensor,shape), add(tensor,tensor), multiply(tensor,tensor), sum(tensor), matmul(tensor,tensor). Row-major flat Num data and Int shape in a Map; maximum 10 million elements; elementwise operations require identical shapes; matmul is rank 2 only.
- ai: relu, sigmoid, tanh, softmax, mse, dense(input, weights, bias). Weights are [output][input]. CPU only, no automatic differentiation, optimizer, GPU, broadcasting or model import.

Example:
```
use clock
start = clock.nanos()
# work here
finish = clock.nanos()
say finish - start
```

This is an unverified development preview, not a replacement for NumPy or PyTorch. Existing datetime/time APIs are unchanged.
