# Tracing the Unbounded World

A real-time hybrid **OpenGL 3.3** and **BVH-accelerated CPU ray tracing** renderer built in C++17. It combines an infinite procedural city, skeletal animation, deferred shading, screen-space post-processing, and seamless raster/ray-traced compositing.

## Features

* **Deferred Shading & Shadows:** Multi-target G-buffer pipeline with procedural ground and emissive building facade textures, Lab 4 skeletal animation and linear blend skinning (`bot.gltf`), and camera-following `2048x2048` PCF directional shadow mapping.
* **Infinite Procedural World:** Deterministic sliding-window `7x7` chunk streaming around the camera with varied monoliths, glowing rooftop beacons, central mirror monuments, orbiting kinetic orbs, and horizon-matched twilight sky and exponential-squared fog.
* **Screen-Space Post-Processing:**
  * **SSAO:** 32-sample hemisphere ambient occlusion with a 4x4 noise rotation texture and 4x4 box blur.
  * **HDR Bloom:** MRT bright-pass extraction followed by 8 half-resolution separable Gaussian ping-pong blur passes and exposure tone mapping.
* **Hybrid BVH Ray Tracing:**
  * Multithreaded CPU ray tracer (`std::thread` with dynamic 4-row tile dispatch) accelerated by an AABB BVH.
  * Supports recursive mirror reflections, jittered area-light soft shadows, 1-bounce cosine-weighted diffuse global illumination, and progressive Monte Carlo accumulation (up to `64 spp`) when stationary.
  * Blends directly with the OpenGL HDR buffer in `composite.frag` prior to bloom and tone mapping.

## Repository Structure

```text
unbounded_world/
├── CMakeLists.txt
├── README.md
├── external/               # GLFW, GLAD, GLM, tinygltf
└── project/
    ├── model/bot/          # bot.gltf animated character asset
    ├── render/             # Shader loading utilities (shader.h / shader.cpp)
    ├── shader/             # GLSL 3.3 shaders (shadow, gbuffer, ssao, lighting, blur, composite)
    └── src/                # main.cpp, world.h, renderer.h, raytracer.h, tinygltf_impl.cpp
```

## Build & Run

Make sure to compile in **Release** mode so the CPU ray tracer runs with full compiler optimizations, and launch `./unbounded_world` from inside `build/` so relative shader and model paths (`../project/...`) resolve correctly.

```bash
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j8
./unbounded_world
```

## Controls

| Key / Input | Action |
| :--- | :--- |
| `W` / `S` or `UP` / `DOWN` | Move forward / backward |
| `A` / `D` | Strafe left / right |
| `Q` / `E` | Move down / up |
| `LEFT` / `RIGHT` or Left-Mouse Drag | Look around |
| `O` | Toggle SSAO on / off |
| `B` | Toggle HDR Bloom on / off |
| `R` | Cycle Ray Tracing mode (`OFF` → `HYBRID` → `SPLIT` → `FULL`) |
| `[` / `]` | Slide divider in `SPLIT` mode, or adjust diffuse blend weight in `HYBRID` mode |
| `SPACE` | Pause / resume animation (pausing enables progressive RT accumulation up to `64 spp`) |
| `1` / `2` | Decrease / increase animation speed |
| `ESC` | Exit application |

## Ray Tracing Modes

* **`OFF`:** Pure OpenGL deferred rasterization with SSAO and Bloom.
* **`HYBRID`:** 100% ray-traced mirror reflections on reflective surfaces, blended with OpenGL on diffuse surfaces via `[` / `]`.
* **`SPLIT`:** Side-by-side comparison curtain (OpenGL on the left, ray-traced HDR on the right).
* **`FULL`:** Full-screen ray-traced HDR output passed through the same bloom and tone-mapping pipeline.

## Window Title Readout

The title bar displays live FPS along with active post-processing states, the current ray-tracing mode, and the accumulated sample count (`spp`) when ray tracing is enabled.