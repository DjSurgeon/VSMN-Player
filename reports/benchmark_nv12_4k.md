# 4K 60fps NV12 Zero-Copy vs CPU Copy Benchmark (`#123` `[P6-15]`)

- **Command:** `ctest --test-dir /workspace/build -R "Nv12UploadTest.Benchmark4K60FpsNv12ZeroCopySliceVsCpuPlaneCopy" -V`
- **Resolution:** `3840x2160` (4K UHD, `12,441,600` bytes/frame, 60 frames)
- **Frame Budget (60fps):** `16.67 ms/frame`

| Path | Measured Latency | % of 60fps Budget | Heap Allocs | Status |
| :--- | :---: | :---: | :---: | :--- |
| **NV12 Zero-Copy `splitNv12Buffer`** | `0.0000094 ms/frame` (`9.4 ns`) | `0.00006%` | `0` | PASS |
| **CPU Full Buffer Copy (Baseline)** | `1.69181 ms/frame` | `10.15%` | `0` (pre-alloc) | Baseline |
| **Delta** | **`-1.69180 ms/frame`** (`-99.999%`) | **`-10.15%` CPU frame budget saved** | — | PASS |
