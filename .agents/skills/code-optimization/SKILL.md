---
name: code-optimization
description: On-demand performance engineering guidelines for coding: cache-locality, data-oriented design (DOD), render batching, and evidence-based profiling.
---

# Code Optimization & Performance Engineering Skill

This on-demand skill guides the **Coding Agent** in writing performant, cache-friendly, and latency-sensitive game engine code across hardware tiers.

---

## 1. Data-Oriented Design (DOD) & Memory Hierarchy

1. **Contiguous Memory Storage**:
   * Store entities and components in contiguous arrays (`std::vector` / flat buffers) or Structure-of-Arrays (SoA) / `SparseSet` pools rather than pointer-chasing object graphs.
   * Maximize L1/L2/L3 CPU cache hit rates in hot loops (ECS updates, physics integration, batch submission).
2. **Component Layout**:
   * Keep components compact Plain Old Data (POD) structs where practical.
   * Group hot fields together and respect alignment (e.g., 64-byte cache lines) when beneficial.

---

## 2. Zero-Allocation Inner Loops

1. **Frame Loop Budget**:
   * **Rule**: Zero heap allocations (`malloc`, `new`, `std::vector::push_back` beyond reserved capacity) inside per-frame ticks (`Update()`, `Render()`, physics stepping, event polling).
   * Pre-allocate buffers, dynamic arrays, and render queues during initialization or scene loading.
2. **Temporary Containers**:
   * Reuse pre-allocated scratch buffers or fixed-capacity containers for per-frame intermediates (collision pairs, visible entity lists).

---

## 3. Renderer & OpenGL Batching Optimization

1. **Minimize Draw Calls**:
   * Never issue individual draw calls per sprite or primitive when batchable.
   * Route draw commands through `RenderQueue` sorted by shader program, texture binding, and Z-depth (front-to-back opaque; back-to-front transparent).
2. **State Caching & Buffer Layout**:
   * Eliminate redundant OpenGL state changes (bound VAO, shader, texture slots, blend/depth state).
   * Stream dynamic geometry through batched VBOs (`glBufferSubData` or persistent mapping) with aligned vertex layouts suited to access patterns.

---

## 4. Multi-Machine Scaling & Evidence-Based Profiling

* **Low-Spec Baseline**: Target smooth 60 FPS on modest integrated GPUs as well as discrete desktop GPUs.
* **Algorithmic Complexity**: Use spatial partitioning (uniform grid / BVH) or indexed lookups to preserve $O(n)$ or $O(n \log n)$ scaling instead of $O(n^2)$ scans.
* **Measure Before Optimizing**: Never sacrifice readability for speculative micro-optimizations without profiling evidence. Measure with `std::chrono::steady_clock` on `Release` builds (`-O3 -DNDEBUG`) and record before/after baselines.
