# C++ Rendering Journey

A deliberately small C++20 project for learning modern C++ through graphics-oriented work.

## Rider setup on Windows

1. Open this directory in Rider.
2. Open **Settings | Build, Execution, Deployment | Toolchains**.
3. Select or add a **Visual Studio** toolchain. Rider should detect the MSVC compiler from an installed Visual Studio or Visual Studio Build Tools instance.
4. Select Rider's bundled CMake and bundled Ninja, or valid local installations.
5. In **Settings | Build, Execution, Deployment | CMake**, enable the `debug` preset. If Rider is not using presets, create a Debug profile with the Ninja generator and the Visual Studio toolchain.
6. Build and run the `rendering_sandbox` target.

For AddressSanitizer runs, select the `debug-asan` preset instead of `debug`.

For the DirectX sandbox, select the `debug-directx` preset and build/run the `directx_sandbox` target. It opens a 960x540 Win32 window, clears the DirectX 12 swap-chain back buffer to a bright blue color, and draws the first GPU triangle. This target requires a Visual Studio toolchain environment with the Windows SDK include/library paths and a DirectX 12-capable adapter.

Expected output:

```text
Wrote cpu_renderer_00_diagnostic.ppm
Wrote cpu_renderer_00_diagnostic.bmp
Wrote cpu_renderer_01_framebuffer.ppm
Wrote cpu_renderer_01_framebuffer.bmp
Wrote cpu_renderer_02_primitives.ppm
Wrote cpu_renderer_02_primitives.bmp
Wrote cpu_renderer_03_triangles.ppm
Wrote cpu_renderer_03_triangles.bmp
Wrote cpu_renderer_04_raster_rules.ppm
Wrote cpu_renderer_04_raster_rules.bmp
Wrote cpu_renderer_05_clipping.ppm
Wrote cpu_renderer_05_clipping.bmp
Wrote cpu_renderer_06_triangle_pipeline.ppm
Wrote cpu_renderer_06_triangle_pipeline.bmp
Wrote cpu_renderer_07_depth.ppm
Wrote cpu_renderer_07_depth.bmp
Wrote cpu_renderer_08_depth_debug.ppm
Wrote cpu_renderer_08_depth_debug.bmp
Wrote cpu_renderer_09_depth_compare.ppm
Wrote cpu_renderer_09_depth_compare.bmp
Wrote cpu_renderer_10_depth_range.ppm
Wrote cpu_renderer_10_depth_range.bmp
Wrote cpu_renderer_11_depth_range_debug.ppm
Wrote cpu_renderer_11_depth_range_debug.bmp
Wrote cpu_renderer_12_vec2_transform.ppm
Wrote cpu_renderer_12_vec2_transform.bmp
Wrote cpu_renderer_13_vec2_rotation.ppm
Wrote cpu_renderer_13_vec2_rotation.bmp
Wrote cpu_renderer_14_transform2d.ppm
Wrote cpu_renderer_14_transform2d.bmp
Wrote cpu_renderer_15_vec3_projection.ppm
Wrote cpu_renderer_15_vec3_projection.bmp
Wrote cpu_renderer_16_transform3d_projection.ppm
Wrote cpu_renderer_16_transform3d_projection.bmp
Wrote cpu_renderer_17_transform3d_rotation.ppm
Wrote cpu_renderer_17_transform3d_rotation.bmp
Wrote cpu_renderer_18_matrix_transform.ppm
Wrote cpu_renderer_18_matrix_transform.bmp
Wrote cpu_renderer_19_model_transform.ppm
Wrote cpu_renderer_19_model_transform.bmp
Wrote cpu_renderer_20_parent_child_transform.ppm
Wrote cpu_renderer_20_parent_child_transform.bmp
Wrote cpu_renderer_21_camera_position.ppm
Wrote cpu_renderer_21_camera_position.bmp
Wrote cpu_renderer_22_camera_yaw.ppm
Wrote cpu_renderer_22_camera_yaw.bmp
Wrote cpu_renderer_23_near_plane.ppm
Wrote cpu_renderer_23_near_plane.bmp
Wrote cpu_renderer_24_indexed_mesh.ppm
Wrote cpu_renderer_24_indexed_mesh.bmp
Wrote cpu_renderer_25_multiple_meshes.ppm
Wrote cpu_renderer_25_multiple_meshes.bmp
Wrote cpu_renderer_26_flat_shading.ppm
Wrote cpu_renderer_26_flat_shading.bmp
Wrote cpu_renderer_27_vertex_lighting.ppm
Wrote cpu_renderer_27_vertex_lighting.bmp
Wrote cpu_renderer_28_textured_triangle.ppm
Wrote cpu_renderer_28_textured_triangle.bmp
Wrote cpu_renderer_29_textured_quad.ppm
Wrote cpu_renderer_29_textured_quad.bmp
Wrote cpu_renderer_30_render_context.ppm
Wrote cpu_renderer_30_render_context.bmp
Raster stats wide triangle: bbox pixels=31265, covered pixels=15456
Raster stats thin triangle: bbox pixels=8405, covered pixels=3980
Wrote cpu_renderer_31_raster_stats.ppm
Wrote cpu_renderer_31_raster_stats.bmp
Wrote cpu_renderer_32_cached_matrices.ppm
Wrote cpu_renderer_32_cached_matrices.bmp
```

The CMake preset selects Ninja, while Rider's Visual Studio toolchain supplies MSVC and its required environment. Avoid running the preset from an ordinary PowerShell window unless the MSVC developer environment has been initialized.

## Project conventions

- C++20, with compiler-specific language extensions disabled.
- High warning levels (`/W4 /permissive-` on MSVC).
- AddressSanitizer is available through the `debug-asan` preset.
- Source files live in `src/`; reusable headers can be added under `include/` when the project actually needs them.
- Generated build files live under `out/` and are not committed.

## Learning preference

When explaining C++ concepts in this project, compare them to similar C# concepts when possible. Point out where the comparison is only approximate, especially for ownership, lifetimes, memory layout, value types, references, templates, and compile-time behavior.

Do not treat this as a beginner programming course. The learner already knows programming through C#. Focus the C++ refresher on things C# normally hides or automates: lifetime, ownership, memory, value semantics, compilation, and data layout.

Core early sequence: lifetime, then pointers/references, then ownership/RAII, then copy/move.

## Learning block workflow

Treat each roadmap item as a chapter, not as a single lesson. Each chapter must be broken into small numbered functionality blocks. A block should add or inspect one focused piece of behavior at most.

Rendering blocks should be practical first. Most blocks should produce a visible artifact, usually a `.ppm` image, and a block without visible output should be followed by one that draws something. Prefer small concrete images that prove the idea over long abstract explanations.

Keep chat explanations compact. Put focused outside reading targets in the README or block handoff when extra background would help, instead of pasting long reference material into chat. Reading targets should name specific topics, terms, docs pages, or algorithms to look up.

Verification should test understanding without requiring long essays. Prefer several short-answer questions over one broad answer. Good answer formats include one sentence, a small list, a prediction, a bug diagnosis, or "which line/rule causes this?" questions. Do not ask questions whose wording contains the answer or reduces the task to choosing between obvious alternatives. The learner has Unity shader and renderer-feature experience, so connect blocks to familiar GPU concepts when useful, but still verify the CPU-side mechanism directly.
Do not re-test completed C++ fundamentals, such as basic `const`, references, or pass-by-reference, unless that mechanism is the actual current block. For the renderer track, prefer questions about renderer behavior, data ownership boundaries, pixel output, coordinate rules, and bug diagnosis.

For each functionality block:

1. Start by stating what functionality was added or inspected, not with a question.
2. State what the current block is about in plain terms: the concrete problem it solves, the new behavior it adds or validates, and what visible or runtime result the learner should expect.
3. State what the crucial code does at this step. Name only the files/functions needed to understand the block, and describe only the data flow or control flow that is essential to the current idea. Do not walk through the full program flow unless the full flow is the block.
4. Include explicit research targets when useful: terms, APIs, rules, and adjacent topics the learner should look up or recognize later. Keep these focused on the current block.
5. Explain the important logical blocks that justify why this functionality exists. Use short code snippets only for crucial points, such as ownership, indexing, lifetime, bounds behavior, or render-pipeline data flow. Snippets should be small enough to inspect quickly and should include comments only where the rule or consequence is not obvious.
6. Explain the concept directly.
7. Compare it to C# when the comparison helps, and state where the comparison breaks down.
8. Add C++ code to the program when applicable. The active demo should contain cases for each logical unit being taught: the normal case, useful edge cases, and unsafe/invalid cases as commented-out snippets when they should not compile or should not run.
9. Explain what each case proves. Syntax alone is not enough: each demo should show what the construct allows, what it forbids, and why a C++ programmer would choose it.
10. Ask a verification question after the block explanation only when it is useful.
11. Ask and grade questions one at a time. Stay on the current question until the learner answers successfully, then ask the next question from the same block if one remains.

Do not advance to the next block just because code was written or a demo runs when a verification question is active. The learner's answer gates progress unless the learner explicitly asks to force-skip the current question or block.
Keep verification questions focused. Do not ask the same fact several different ways unless the learner's answer shows a real gap. Prefer short-answer prompts with a narrow target.
Make verification questions demanding enough to test understanding. Avoid yes/no, either/or, and leading questions that reveal the answer. Prefer prompts that require explaining the mechanism, predicting a result, diagnosing a small bug, or naming the rule that applies.
Grade answers strictly. Do not pass an answer just because it contains familiar terms. Require the important relationships and consequences for the current topic to be correct. For ownership/lifetime topics, this specifically means the ownership direction, lifetime consequence, and invalid/empty/dangling distinction must be correct.
When grading, distinguish between a technically allowed pattern and whether it is useful style. For example, repeated identical declarations are allowed because they do not create another definition, but unnecessary repetition inside one file is still redundant; the useful case is that many `.cpp` files can include the same header.
If the learner does not answer a question at all, say that it was unanswered without giving away the answer.
If an answer is partly correct and needs another attempt, prefer replacing the question with an analogous question when that would test the same concept without merely changing variable names. Do not create an analogy if it would be effectively the same question with renamed identifiers.
Verification questions must be answerable from the block explanation. If a question needs outside knowledge, either add that knowledge to the block before asking or reword the question. Use clear English formulations; avoid vague prompts whose target concept is unclear.
Show only the current verification question. Do not list later questions up front.
If a block has several verification questions, ask the first one after showing the block explanation. Ask the next question only after the learner passes the current one.
Do not advance to the next block until every active question in the current block is passed, unless the learner explicitly says to force next, skip the question, or skip the block.
If the learner force-skips a question or block, advance as requested but record it in the active handoff as skipped/unverified, not passed. Include the skipped question/topic and the reason if the learner gave one, such as "learner did not like the question" or "learner chose to force next."
Mark active block progress as `current/max` inside the chapter, for example `1.1/1.4 Image buffer ownership`.

The code demos can be rewritten freely while learning. They do not need to preserve every previous experiment. It is acceptable for one demo file to contain several block functions, but only the current block should be treated as active material.
The active README handoff should preserve the block shape: block name, what functionality was added or inspected, what the crucial code does, ideas/research targets if useful, crucial code snippets if needed, explanation, C# comparison where useful, demo cases, what the cases prove, build/runtime status, and the current verification question only when one is active.

## C++ fundamentals roadmap

Work through these C++ fundamentals before returning to the rendering track:

1. Object lifetime and ownership
   - Scope and lifetime.
   - Constructors and destructors.
   - RAII.
   - Who owns an object and when it dies.

2. Pointers and references
   - 2.1 Object vs reference vs pointer: `T object`, `T& reference`, `T* pointer`.
   - 2.2 Pass by value vs pass by reference vs pass by pointer.
   - 2.3 Nullability: references as required objects, pointers as optional objects with `nullptr`.
   - 2.4 Dereference and member access: `&object`, `*pointer`, and `pointer->member`.
   - 2.5 Const references: `const T&` for read-only borrowing without copying.
   - 2.6 Const pointers: `const T*`, `T* const`, and `const T* const`.
   - 2.7 Dangling references and dangling pointers.
   - 2.8 Borrowing vs owning: raw pointers do not imply ownership.
   - 2.9 Common pointer-like tools: raw pointers, references, `std::unique_ptr`, `std::shared_ptr`, `std::weak_ptr`, and later `std::span`.

3. Stack vs heap
   - 3.1 Automatic storage: local objects are created at declaration and destroyed at scope exit.
   - 3.2 Dynamic storage: `new` creates an object whose lifetime is not tied to the current scope.
   - 3.3 Manual cleanup: why raw `new`/`delete` is fragile and should be rare.
   - 3.4 Heap ownership with RAII: use an owning object to make dynamic storage deterministic.
   - 3.5 Choosing stack vs heap: size, lifetime, ownership, polymorphism, and stable addresses.

4. Smart pointers
   - 4.1 `std::unique_ptr`: exclusive ownership and move-only behavior.
   - 4.2 Passing `std::unique_ptr`: borrow with references, transfer with ownership parameters.
   - 4.3 `std::shared_ptr`: shared ownership and reference count.
   - 4.4 `std::weak_ptr`: observing shared objects without extending lifetime.
   - 4.5 Choosing the right ownership model.

5. Value semantics, copy, and move
   - 5.1 Value semantics and independent copies.
   - 5.2 Copy constructors and copy assignment.
   - 5.3 Shallow copy vs deep copy.
   - 5.4 Move semantics and `std::move`.
   - 5.5 Move-only types.
   - 5.6 Rule of Zero and Rule of Five.

6. `const`
   - 6.1 Const variables: a read-only name for an object or value.
   - 6.2 Const references: borrowed read-only access without copying.
   - 6.3 Const pointers: pointer-to-const vs const-pointer, reviewed in context.
   - 6.4 Const member functions: read-only operations on objects.
   - 6.5 Const correctness: using const in interfaces to express mutation contracts.

7. STL containers
   - 7.1 `std::vector` basics: size, capacity, indexing, `push_back`, and contiguous storage.
   - 7.2 Vector ownership and element lifetime.
   - 7.3 Iterator, pointer, and reference invalidation.
   - 7.4 Iterators and range-based loops.
   - 7.5 Maps and unordered maps.
   - 7.6 Choosing the right container.

8. Classes in C++
   - 8.1 Class basics: public interface, private data, and member initialization.
   - 8.2 Constructors and destructors in classes.
   - 8.3 Encapsulation and invariants.
   - 8.4 `struct` vs `class` in C++.
   - 8.5 Inheritance and virtual functions where relevant.
   - 8.6 Differences from C# classes.

9. Headers, source files, and compilation
   - 9.1 `.h` declares the public interface; `.cpp` defines the implementation.
   - 9.2 Declarations vs definitions.
   - 9.3 Translation units.
   - 9.4 Linking.
   - 9.5 Include guards and `#pragma once`.

10. CMake basics
   - 10.1/10.1 CMake target basics for this project.

11. Lambdas
   - 11.1/11.3 Lambda basics: inline callable behavior.
   - 11.2/11.3 Captures by value and by reference.
   - 11.3/11.3 Lifetime problems with captured references.

12. Templates
   - 12.1/12.4 Function templates and concrete instantiations.
   - 12.2/12.4 Template type requirements and compile-time errors.
   - 12.3/12.4 Class templates and STL container types.
   - 12.4/12.4 Non-type template parameters and fixed-size data.
   - Stay focused on enough templates to understand STL and graphics code.
   - Avoid template-metaprogramming rabbit holes for now.

13. Performance and memory layout
   - 13.1/13.5 Contiguous storage in vectors.
   - 13.2/13.5 Allocations and capacity.
   - 13.3/13.5 Cache-friendly loops.
   - 13.4/13.5 Structs/classes and data layout.
   - 13.5/13.5 Passing by value vs reference in hot paths.

14. Basic concurrency
   - 14.1/14.3 Threads and join.
   - 14.2/14.3 Synchronization and shared data.
   - 14.3/14.3 Lifetime and ownership issues across threads.

15. Tooling and debugging
   - 15.1/15.5 Debugger breakpoints and stepping.
   - 15.2/15.5 Compiler warnings.
   - 15.3/15.5 Sanitizers.
   - 15.4/15.5 Profiler.
   - 15.5/15.5 Deliberately finding bugs like use-after-free.

## Rendering roadmap

This is the active track after the C++ fundamentals pass. It is a primitive CPU/software renderer, not DirectX yet. The goal is to draw real output frequently while learning the pipeline concepts that later map to GPU APIs.

Completed and parked:

1. Image buffer foundation
   - PPM output.
   - `Pixel`, `Point`, `Image`, and `ScreenVertex` types.
   - `std::vector` image buffer and depth buffer.

2. Basic 2D raster output
   - Gradient fill.
   - Rectangles.
   - Circles.
   - Lines.

3. Triangle rasterization
   - Flat triangles.
   - Color-interpolated triangles.
   - Per-pixel interpolated depth.

These older results are useful, but the restarted CPU renderer track may revisit or rewrite them when that improves understanding or code clarity.

Full CPU renderer plan:

0. CPU renderer restart
   - Goal: re-orient the existing code and make the output loop obvious.
   - Draw: diagnostic image, color bars, border/axes, simple triangle.
   - Reading targets: PPM image format, framebuffer/image buffer, row-major storage, screen-space coordinates.
   - Short checks: where pixels live, why `y * width + x` addresses a pixel, where output files are written, what a diagnostic image proves.

1. Image and framebuffer foundation
   - Goal: make `Image` and `Pixel` boring, owned, and easy to trust.
   - Draw: solid clears, gradients, checkerboard, channel test image.
   - Topics: image dimensions, pixel indexing, color representation, clamping, file writing, bounds policy.
   - Reading targets: RGB color, byte vs float color channels, row-major arrays, `std::vector` contiguous storage.
   - Short checks: who owns the pixels, what happens outside bounds, why file output should not own render state.

2. 2D primitive diagnostics
   - Goal: draw simple shapes to expose coordinate and indexing mistakes.
   - Draw: points, lines, rectangles, circles, grid, border, axes.
   - Topics: integer pixel coordinates, inclusive/exclusive ranges, line stepping, clipping to image bounds.
   - Reading targets: Bresenham line algorithm, digital differential analyzer line algorithm, screen-space origin conventions.
   - Short checks: predict which pixels a primitive touches, identify off-by-one errors, explain top-left origin.

3. Triangle rasterization baseline
   - Goal: fill triangles and interpolate simple attributes.
   - Draw: flat triangle, RGB vertex-color triangle, overlapping triangles.
   - Topics: edge functions, barycentric coordinates, bounding boxes, inside tests, color interpolation.
   - Reading targets: triangle rasterization, barycentric coordinates, edge function, winding order.
   - Short checks: why a bounding box is useful, what barycentric weights mean, how winding changes inside tests.

4. Rasterization cleanup
   - Goal: make triangle behavior predictable instead of "seems to work."
   - Draw: triangle test suite image with shared edges, thin triangles, offscreen triangles, and boundary cases.
   - Topics: coordinate conventions, pixel centers, top-left edge rule, clipping/rejecting, degenerate triangles, renderer/image/demo separation.
   - Reading targets: top-left fill convention, half-space rasterization, viewport bounds, degenerate triangle.
   - Short checks: which side owns a shared edge, why cracks/overdraw happen, whether a triangle should be rejected or clipped.

5. Depth buffering
   - Goal: make visibility independent from draw order.
   - Draw: overlapping triangles with depth, depth gradient, grayscale depth debug image.
   - Topics: depth buffer ownership, clearing, depth compare, depth range, interpolated depth.
   - Reading targets: z-buffer, depth test, near/far mapping, precision issues.
   - Short checks: which triangle wins at a pixel, why clear depth matters, how debug views expose depth bugs.

6. Vector and matrix math
   - Goal: build only the math needed to move from 2D screen triangles to 3D.
   - Draw: 2D transformed points/triangles first, then simple projected 3D points.
   - Topics: `Vec2`, `Vec3`, `Vec4`, dot/cross product, matrix layout, point vs direction transforms.
   - Reading targets: dot product, cross product, homogeneous coordinates, row-major vs column-major matrices.
   - Short checks: dot/cross meaning, point vs direction `w`, matrix multiplication order.

7. Transforms
   - Goal: move objects through model space, world space, view space, clip space, and screen space.
   - Draw: translated/scaled/rotated triangle or cube wireframe.
   - Topics: translation, scale, rotation, model matrix, transform composition, homogeneous coordinates.
   - Reading targets: affine transform, model matrix, transform hierarchy, homogeneous divide.
   - Short checks: predict transform order effects, explain why translation needs homogeneous coordinates, identify object/world space.

8. Camera and projection
   - Goal: render from a movable camera instead of hardcoded screen coordinates.
   - Draw: simple 3D object from different camera positions, perspective size change, near/far clipping test.
   - Topics: view matrix, perspective projection, near/far planes, normalized device coordinates, viewport transform.
   - Reading targets: look-at matrix, perspective projection matrix, clip space, NDC, frustum.
   - Short checks: why distant objects appear smaller, what near-plane clipping prevents, how clip/NDC/screen differ.

9. Meshes and vertex/index buffers
   - Goal: draw reusable geometry instead of hand-submitting single triangles.
   - Draw: indexed cube or simple low-poly object.
   - Topics: vertex arrays, index arrays, mesh ownership, triangle assembly, face winding, optional simple file loading later.
   - Reading targets: vertex buffer, index buffer, triangle list, OBJ file basics.
   - Short checks: why indices reduce duplication, how three indices form a triangle, how winding affects culling.

10. Shading basics
   - Goal: compute simple lighting on the CPU.
   - Draw: lit cube or low-poly object with directional light.
   - Topics: normals, normal interpolation decision, directional light, Lambert shading, color/intensity handling.
   - Reading targets: surface normal, Lambert diffuse, normal matrix, flat vs smooth shading.
   - Short checks: why normals are not positions, why back-facing/light-facing surfaces differ, what dot light means.

11. Textures
   - Goal: sample an image using UV coordinates.
   - Draw: textured quad, textured triangle, textured cube face.
   - Topics: UV coordinates, texture storage, nearest sampling, clamping/wrapping, bilinear sampling later, perspective-correct interpolation later if needed.
   - Reading targets: UV mapping, texture sampling, nearest vs bilinear filtering, perspective-correct interpolation.
   - Short checks: map a UV to a texel, diagnose flipped V, explain why affine texture interpolation can look wrong.

12. Renderer organization
   - Goal: make the renderer usable without turning demos into tangled code.
   - Draw: one small scene assembled through draw calls/render state.
   - Topics: framebuffer ownership, draw commands, render state, clear/draw/present-like flow, separating CPU renderer code from lesson demos.
   - Reading targets: render state, draw call, command buffer concept, pipeline stages.
   - Short checks: what data belongs to a mesh vs renderer vs frame, what a draw call needs, why state changes matter.

13. Performance and correctness passes
   - Goal: improve the renderer only after behavior is understandable.
   - Draw: same scene before/after performance work, plus timing output.
   - Topics: avoiding allocations, cache-friendly loops, bounding-box limits, profiling, optional tile experiments.
   - Reading targets: cache locality, branch prediction basics, profiler hot path, data-oriented design.
   - Short checks: identify the hot loop, explain why allocation in a pixel loop is bad, compare algorithmic vs micro optimization.

14. CPU renderer to graphics API bridge
   - Goal: map what was built on CPU to GPU concepts before starting DirectX.
   - Draw: no major new renderer feature required; use diagrams or side-by-side naming from existing CPU renderer code.
   - Topics: framebuffer to render target, vertex/index arrays to GPU buffers, C++ shading code to shaders, render state to pipeline state, draw functions to draw calls.
   - Reading targets: GPU pipeline overview, vertex shader, pixel shader, pipeline state, command list.
   - Short checks: map each CPU renderer concept to the GPU equivalent, explain what work moves from CPU to GPU, identify what DirectX will make explicit.

## Graphics API roadmap

This track starts with DirectX 12 on Windows. The goal is not to replace the CPU renderer immediately; it is to map each explicit GPU object and command back to renderer concepts that are already familiar from the software path.

1. DirectX 12 window and clear
   - Goal: create the smallest visible GPU frame: window, device, swap chain, render target view, command queue/list, resource barriers, present, and fence synchronization.
   - Draw: clear the swap-chain back buffer to one color.
   - Topics: Win32 window, DXGI factory, D3D12 device, swap chain, back buffers, descriptor heap, render target view, command queue, command allocator, command list, resource state transition, fence.
   - Reading targets: DirectX 12 device, swap chain, render target view, resource barrier, command queue, fence.
   - Short checks: identify the DirectX object equivalent of the CPU framebuffer, explain why barriers are explicit, explain why the command list must be submitted before `Present`.

2. DirectX 12 triangle
   - Goal: draw the first GPU triangle with a vertex buffer and minimal shaders.
   - Draw: one colored triangle.
   - Topics: vertex buffer, root signature, pipeline state object, input layout, vertex shader, pixel shader, viewport/scissor.
   - Reading targets: HLSL, pipeline state object, input assembler, vertex buffer view, viewport, scissor rectangle.
   - Short checks: trace one vertex from CPU memory through input assembler, vertex shader, rasterizer, pixel shader, and render target.

3. DirectX draw organization
   - Goal: make repeated draw calls explicit before adding larger mesh data.
   - Draw: overlapping geometry with per-draw constant-buffer data and depth testing.
   - Topics: root CBVs, 256-byte constant-buffer alignment, draw order, depth buffer, DSV binding, depth compare.
   - Reading targets: constant buffer view, root signature parameter, depth-stencil view, depth compare function.
   - Short checks: explain what data changes per draw, why each draw needs stable constants, and which pipeline pieces make depth testing work.

4. DirectX indexed geometry
   - Goal: draw reusable geometry through a vertex buffer plus an index buffer.
   - Draw: an indexed quad made from two triangles and four shared vertices.
   - Topics: index buffer, index-buffer view, `DXGI_FORMAT_R16_UINT`, triangle-list assembly, `DrawIndexedInstanced`.
   - Reading targets: input assembler, index buffer, indexed triangle list, 16-bit vs 32-bit indices.
   - Short checks: trace how six indices reference four vertices to produce two triangles.

5. DirectX resize handling
   - Goal: keep render-target, depth-buffer, viewport, and scissor state matched to the current window size.
   - Draw: the same indexed DirectX scene, but resilient to window resizing.
   - Topics: `WM_SIZE`, swap-chain resize, RTV recreation, DSV recreation, viewport/scissor update, minimized windows.
   - Reading targets: `IDXGISwapChain::ResizeBuffers`, swap-chain back buffers, render-target views, depth-stencil views, client area size.
   - Short checks: explain why stale size-dependent GPU resources must be released and rebuilt.

6. DirectX indexed 3D shape
   - Goal: move from flat indexed 2D geometry to a simple reusable 3D shape.
   - Draw: animated indexed cube wireframes.
   - Topics: line-list topology, indexed edge lists, simple 3D rotation/projection, per-draw transform constants.
   - Reading targets: `D3D_PRIMITIVE_TOPOLOGY_LINELIST`, indexed wireframe, cube vertices/edges, homogeneous clip space.
   - Short checks: explain how pairs of indices form lines and how topology changes index grouping.

## Current learning state

Active track: DirectX 12 graphics API. The primitive CPU/software renderer track is complete through chapter 14.

Current chapter:

- 18. Texture sampling controls.

Current gated substep:

- 18.3/18.3 Texture filtering.

Current block notes:

- Active DirectX context: the sandbox has progressed past mesh layout, lighting, default-heap geometry upload, and a procedural checker texture/SRV path.
- Active 18.3 focus: press `F` to compare point and bilinear filtering on the pyramid. It starts with bilinear filtering, WRAP addressing, and 1x1 UV scale. `M` toggles WRAP/CLAMP; `T` toggles 1x1/3x2 scale. The cube stays at 1x1 with point filtering and WRAP.
- Chapter 18 sequence: 18.1 per-draw UV tiling (passed), 18.2 sampler address modes (passed), 18.3 texture filtering (passed). Chapter 18 verification is complete; no question is active.
- Completed verification 18.2: all three questions passed, covering WRAP/CLAMP lookups, why out-of-range UVs reveal the difference, and the per-draw flag selecting a static sampler in the pixel shader.
- Completed verification 18.1: all three questions passed, covering repeat density, per-draw constant binding, and zero scale producing one uniform texture color.
- Completed verification 17.3: all three questions passed in chat. Shared draw constants could be overwritten while an earlier frame reads them; wait for a slot's recorded fence before rewriting it; bind the same slot's buffer that received the CPU writes.
- Completed verification 16.1: the learner identified frame constants, draw constants, mesh resources, and descriptor resources as separate logical buckets, and explained why draw constants do not belong inside `MeshGeometry`.
- Completed verification 16.2: the learner identified that `DrawItem` stores its draw-constant index but only points at reusable mesh geometry, keeping the mesh as a shared source of truth.
- Completed verification 16.3: the learner identified the ownership chain `DirectXTriangleDemo -> frame_resources_ -> frame_constant_buffer`, and explained that the D3D12 buffer handle and mapped CPU pointer describe the same frame constant allocation.
- Completed verification 17.1: the learner explained that the command allocator and frame constant buffer both belong to the same buffered frame slot, and that each slot needs a fence value before full per-frame reuse is safe.
- Completed verification 17.2: the learner explained that per-frame fence values mark each frame slot's previous work as complete/ready for reuse, and that full waits remain acceptable for rare boundary operations.
- Completed functionality: CPU renderer chapter 14 bridge/wrap-up is accepted; `cpu_renderer_14_transform2d.bmp` visually confirms reusable 2D transform placement with scale, rotation, translation, and origin markers.
- Added functionality: optional `directx_sandbox` target writes the first GPU-visible frame by clearing a DirectX 12 swap-chain back buffer to an obvious blue.
- Build status: default `rendering_sandbox` debug build still succeeds.
- Build status: `debug-directx` preset builds `directx_sandbox.exe` when launched through the Visual Studio developer environment so Windows SDK paths are available.
- Completed verification: the back buffer must be in render-target state while clearing because the GPU is writing the frame, then return to present state before `Present(...)` because presentation expects a display-ready swap-chain buffer.
- Completed verification: the fence gives the CPU a precise signal that submitted GPU work is finished, so command allocators and back-buffer resources are not reused while the GPU may still be reading or writing them.
- Added functionality: `directx_sandbox` now draws a colored triangle on top of the blue clear frame.
- Added DirectX pieces: embedded HLSL vertex/pixel shaders, empty root signature, graphics pipeline state object, input layout, upload-heap vertex buffer, viewport, scissor rectangle, and `DrawInstanced(3, 1, 0, 0)`.
- Completed verification: `pipeline_desc.InputLayout` attaches the input element layout that tells DirectX how to interpret each `Vertex`; the vertex shader receives the interpreted vertex data first.
- Completed verification: the first triangle could use an empty root signature because the shaders did not read shader-visible resources yet, but it still needed a graphics pipeline state object to define the compatible draw configuration: shaders, input layout, fixed-function states, primitive type, and render-target format.
- Added functionality: `directx_sandbox` now uses a root constant-buffer view and upload-heap frame constant buffer to move and tint the triangle without changing the vertex buffer.
- Build status: `debug-directx` builds after the constant-buffer change when launched through `vcvars64.bat`.
- Completed verification: the triangle moves because `update_frame_constants()` changes the constant-buffer values bound through the root signature; the input layout stays unchanged because the `Vertex` byte layout, offsets, and formats did not change.
- Added functionality: `directx_sandbox` now records two draw calls that reuse the same vertex buffer but bind different 256-byte-aligned constant-buffer slots before each draw.
- Critical DirectX issue: if two draws need different constants, binding the same mutable constant-buffer GPU address twice is not enough; each draw needs a stable constant data location for the GPU to read when the command list executes.
- Build status: `debug-directx --target directx_sandbox` builds after the two-draw constant-buffer-slot change.
- Completed verification: the two triangles differ because each draw call binds a different constant-buffer slot before drawing; `draw_count = 2` means two draw calls, not two separate meshes.
- Completed verification: `draw_constant_stride` is 256-byte aligned because each root CBV GPU address must satisfy DirectX 12 constant-buffer alignment requirements.
- Completed verification: reusing one mutable constant-buffer slot for both draws can make both draws read the final overwritten constants, because command-list recording stores the GPU address binding rather than copying CPU-side constant data per draw.
- Added functionality: `directx_sandbox` now deliberately overlaps the two triangle draws and makes the draw order explicit with `draw_order{0, 1}`.
- Critical DirectX issue: because depth testing is disabled and blending is disabled, overlapping pixels are resolved by command order; the later draw writes over earlier color in the render target.
- Build status: `debug-directx --target directx_sandbox` builds after the draw-order/overlap change.
- Completed verification: with depth disabled, DirectX does not choose the nearer triangle; with blending disabled, later opaque draw commands overwrite earlier pixels in the overlap.
- Completed verification: changing `draw_order{0, 1}` to `{1, 0}` reverses which triangle writes last and therefore which one appears on top in the overlap.
- Completed verification: blending is explicit render state in DirectX; if additive blending were enabled, overlapping colors would be combined instead of the later color simply replacing the earlier one.
- Added functionality: `directx_sandbox` now creates and binds a `DXGI_FORMAT_D32_FLOAT` depth buffer, clears it to `1.0`, enables `D3D12_COMPARISON_FUNC_LESS`, and gives each draw a different shader depth.
- Critical DirectX issue: depth testing only works when the pipeline state enables depth, a compatible DSV format is declared, a depth-stencil view is bound, and the depth buffer is cleared to a value that lets nearer fragments pass.
- Build status: `debug-directx --target directx_sandbox` builds after the depth-buffer change.
- Completed verification: orange stays visible in the overlap because it writes depth `0.25` first, blue later has depth `0.65`, and `D3D12_COMPARISON_FUNC_LESS` rejects the farther blue fragment against the stored nearer value.
- Completed verification: clearing depth to `1.0f` matters because this setup uses the usual normalized DirectX depth range where `1.0` is far; with a less-than test, real fragments like `0.25` and `0.65` pass the cleared value.
- Completed verification: depth testing required coordinated changes: per-draw depth values, shader position depth output, depth resource creation, DSV heap/view creation, DSV binding and clearing, enabled depth state, and matching `pipeline_desc.DSVFormat`.
- Skipped/unverified: row-major index question, "For an image with `width = 100`, what index stores pixel `(7, 3)`?" Learner asked to go next.
- Skipped/unverified: color clamping question, "What value will `make_pixel(300, -10, 64)` store in each channel?" Learner asked to go next block.
- Completed functionality: framebuffer foundation output writes `cpu_renderer_01_framebuffer.ppm`.
- Completed functionality: 2D primitive diagnostics output writes `cpu_renderer_02_primitives.ppm`.
- Completed functionality: triangle rasterization baseline output writes `cpu_renderer_03_triangles.ppm`.
- Completed functionality: rasterization cleanup test-suite output writes `cpu_renderer_04_raster_rules.ppm`.
- Completed functionality: clipping/rejection output writes `cpu_renderer_05_clipping.ppm`.
- Completed functionality: triangle pipeline checkpoint output writes `cpu_renderer_06_triangle_pipeline.ppm`.
- Completed functionality: depth buffering output writes `cpu_renderer_07_depth.ppm`.
- Completed functionality: depth debug output writes `cpu_renderer_08_depth_debug.ppm`.
- Completed functionality: depth compare-rule output writes `cpu_renderer_09_depth_compare.ppm`.
- Completed functionality: depth range output writes `cpu_renderer_10_depth_range.ppm`.
- Completed functionality: depth range debug output writes `cpu_renderer_11_depth_range_debug.ppm`.
- Completed functionality: 2D vector transform output writes `cpu_renderer_12_vec2_transform.ppm`.
- Completed functionality: 2D vector rotation output writes `cpu_renderer_13_vec2_rotation.ppm`.
- Completed functionality: 2D transform helper output writes `cpu_renderer_14_transform2d.ppm`.
- Completed functionality: 3D point projection output writes `cpu_renderer_15_vec3_projection.ppm`.
- Completed functionality: 3D transform projection output writes `cpu_renderer_16_transform3d_projection.ppm`.
- Completed functionality: 3D Y-rotation projection output writes `cpu_renderer_17_transform3d_rotation.ppm`.
- Completed functionality: matrix transform output writes `cpu_renderer_18_matrix_transform.ppm`.
- Completed functionality: model transform output writes `cpu_renderer_19_model_transform.ppm`.
- Completed functionality: parent-child transform output writes `cpu_renderer_20_parent_child_transform.ppm`.
- Completed functionality: camera position output writes `cpu_renderer_21_camera_position.ppm`.
- Completed functionality: camera yaw output writes `cpu_renderer_22_camera_yaw.ppm`.
- Completed functionality: near-plane rejection output writes `cpu_renderer_23_near_plane.ppm`.
- Completed functionality: indexed mesh output writes `cpu_renderer_24_indexed_mesh.ppm`.
- Completed functionality: multiple meshes output writes `cpu_renderer_25_multiple_meshes.ppm`.
- Completed functionality: flat shading output writes `cpu_renderer_26_flat_shading.ppm`.
- Completed functionality: vertex lighting output writes `cpu_renderer_27_vertex_lighting.ppm`.
- Completed functionality: textured triangle output writes `cpu_renderer_28_textured_triangle.ppm`.
- Completed functionality: textured quad output writes `cpu_renderer_29_textured_quad.ppm`.
- Completed functionality: render context output writes `cpu_renderer_30_render_context.ppm`.
- Completed functionality: raster stats output writes `cpu_renderer_31_raster_stats.ppm`.
- Completed functionality: cached matrices output writes `cpu_renderer_32_cached_matrices.ppm`.
- Completed refactor: `Framebuffer` now owns named `DepthState`, `DepthCompare::Less`, and `write_pixel_depth_tested(...)`.
- Completed verification: bounding boxes limit pixel tests to the triangle's possible coverage area.
- Completed verification: barycentric weights interpolate per-pixel color and depth.
- Completed verification: accepting both windings is useful until explicit culling/render state is introduced.
- Completed verification: clearing depth prevents stale depth values from blocking the next frame.
- Completed verification: shared-edge ownership prevents cracks or double-filled pixels.
- Completed verification: degenerate collinear triangles have zero area and should draw no filled pixels.
- Completed verification: clipping the scan bounds avoids looping invalid framebuffer coordinates one at a time.
- Completed verification: current clipping changes only the pixel loop range, not the triangle vertex positions.
- Completed verification: one shared triangle coverage path prevents flat and gradient triangles from drifting into inconsistent rasterization rules.
- Completed verification: nearer triangles win because smaller depth values pass the depth test regardless of submission order.
- Completed verification: clearing depth to infinity lets the first real fragment pass a strict smaller-depth test.
- Completed verification: depth debug maps smaller depth to brighter grayscale by using `(1.0 - depth) * 255`.
- Completed verification: equal-depth fragments are rejected by the strict less-than compare rule.
- Completed verification: a later fragment wins only when its depth is smaller than the stored depth.
- Completed verification: centralizing depth writes in `Framebuffer::write_pixel_depth_tested(...)` prevents draw paths from drifting into inconsistent visibility rules.
- Completed verification: a `1.25` depth value still passes against cleared infinity because the real depth test does not clamp; only the debug visualization clamps for display.
- Completed verification: a pixel with incoming depth `0.4` replaces stored depth `0.7`, updating both color and depth because smaller depth is nearer.
- Completed verification: adding an offset changes position while preserving shape; increasing x moves right in screen space.
- Completed verification: rotating local vertices before adding screen-space offset keeps the triangle spinning around its own local origin instead of orbiting around the screen origin.
- Completed verification: scale and rotation must happen before translation so object placement is not scaled or rotated around the screen origin.
- Completed verification: dividing by larger `z` produces a smaller projection scale, so farther objects appear smaller.
- Completed verification: reusable local mesh vertices stay separate from per-instance 3D position/scale transform data.
- Completed verification: 3D rotation must happen before projection because projection discards the full 3D position.
- Completed verification: with column-vector style, `translation * rotation * scale * point` applies the rightmost scale matrix first.
- Completed verification: one local vertex path goes through transform matrix, projection, rasterization, and depth-tested framebuffer output.
- Completed verification: triangle local vertices belong to mesh data, while position/rotation/scale belong to the model matrix.
- Completed verification: changing a parent transform changes child world transforms even when child-local transforms stay unchanged.
- Completed verification: child vertex path is mesh local, child-local transform, parent/world transform, projection, rasterization, color/depth interpolation, and depth-tested write.
- Completed verification: subtracting camera position converts world coordinates into camera-relative coordinates before projection.
- Completed verification: world-to-camera uses inverse camera yaw so camera viewing direction becomes the reference direction.
- Completed verification: near-plane rejection is simpler than clipping because it only checks and skips, while clipping must compute new intersection geometry.
- Completed verification: world position is relative to the scene origin; camera-space position is relative to the camera.
- Completed verification: index buffers let shared-edge vertices be stored once and referenced by multiple triangles.
- Completed verification: multiple draw calls can share the same framebuffer, camera, screen center, and rendering path while changing mesh data, model matrix, and color/material data.
- Completed verification: mesh data contains vertices/indices, per-draw data contains model matrix and material/color, framebuffer/render state contains the framebuffer/depth state/camera target context.
- Completed verification: the cross product of two triangle edges gives a vector perpendicular to the triangle surface, with direction depending on vertex order.
- Completed verification: per-vertex lighting can create a triangle gradient because each vertex normal produces a different light dot product and color interpolation fills the pixels between them.
- Completed verification: flat shading computes one lit color per triangle, while per-vertex lighting computes lit colors at vertices and interpolates them.
- Completed verification: interpolating UVs lets each covered pixel sample a different texture location; one UV for the whole triangle would produce one sampled color.
- Completed verification: textured vertices need position for geometry placement and UV for texture lookup.
- Completed verification: textured pixel path is barycentric weights, UV interpolation, texture sample, sampled texel color, and depth-tested framebuffer write.
- Completed verification: render context owns shared frame/view state, while mesh, model matrix, texture, and material stay per-draw.
- Completed verification: model matrix belongs to per-draw data because it describes one object instance placement for that draw.
- Completed verification: bounding-box pixels are usually larger than covered pixels because the axis-aligned rectangle contains non-triangle pixels that fail edge tests.
- Completed verification: cached model matrices are useful only while transform inputs are unchanged; changed transforms require rebuilding the matrix.
- Completed verification: stale cached data is dangerous because the renderer can draw old derived data after the source data changed.
- Completed verification: if textured geometry shape is correct but texture is scrambled, inspect UV attributes, vertex layout/stride, index-to-UV association, coordinate convention, and sampler behavior first.
- Completed verification: if GPU depth appears draw-order dependent, inspect whether a depth buffer is bound, depth testing is enabled, compare mode is correct, clear value matches the convention, and shader depth output is compatible.
- Added functionality: `directx_sandbox` now uses indexed geometry. The shared geometry has four vertices and six 16-bit indices, binds a `D3D12_INDEX_BUFFER_VIEW`, and renders through `DrawIndexedInstanced(6, 1, 0, 0, 0)`.
- Critical DirectX issue: the input assembler now reads vertex data and index data together. Each index selects one vertex from the bound vertex buffer, so the index buffer controls triangle assembly without duplicating shared vertex attributes.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the indexed-geometry change.
- Completed verification 1/3: index list `0, 1, 2, 0, 2, 3` builds triangles `(0, 1, 2)` and `(0, 2, 3)`, reusing vertices `0` and `2` across both triangles.
- Completed verification 2/3: `DXGI_FORMAT_R16_UINT` tells DirectX each index element is a 16-bit unsigned integer, so the input assembler advances through the index buffer in 2-byte index units.
- Completed verification 3/3: the vertex buffer owns vertex attributes such as position/color, while the index buffer owns triangle assembly order.
- Added functionality: `directx_sandbox` now handles `WM_SIZE` by resizing the swap chain, recreating render-target views from the new back buffers, recreating the depth buffer at the new client size, and updating viewport/scissor state.
- Critical DirectX issue: render-target resources, depth resources, and viewport/scissor dimensions are size-dependent; keeping old resources after a resize leaves the renderer targeting stale dimensions.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the resize-aware render-target change.
- Completed verification 1/3: old back-buffer references must be released before `ResizeBuffers(...)`, and the size-matched depth buffer, viewport, and scissor state must be rebuilt for the new client area.
- Completed verification 2/3: `wait_for_gpu()` prevents the CPU from releasing render-target or depth resources while submitted GPU work may still reference them.
- Completed verification 3/3: after resizing, viewport and scissor dimensions must be updated to match the new client area, not just the RTV/DSV resources.
- Added functionality: `directx_sandbox` now treats zero-width or zero-height `WM_SIZE` events as minimized state, skips resize-buffer work for that invalid size, and pauses rendering while minimized.
- Critical DirectX issue: zero-size client areas are not useful render target dimensions, so the renderer should not recreate swap-chain/depth resources or record draw commands until a nonzero size returns.
- Completed verification 1/3: zero width or height means there is no drawable client area, so resize and draw work should be skipped until a real size returns.
- Skipped/unverified 2/3: role of `is_minimized_` in `render()` versus only skipping `ResizeBuffers(...)`; learner requested skip because the part is basic.
- Skipped/unverified 3/3: restore-path behavior after returning from minimized state; learner requested skip because the part is basic.
- Added functionality: `directx_sandbox` now draws two animated indexed cube wireframes using eight cube vertices, twenty-four 16-bit edge indices, line-list topology, and per-draw position/rotation/tint constants.
- Critical DirectX issue: `D3D_PRIMITIVE_TOPOLOGY_LINELIST` consumes indices in pairs, not triples, so the same index buffer idea now assembles line segments instead of triangles.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the indexed cube wireframe change.
- Completed verification 1/3: a line list groups indices in sequential pairs such as `(4, 5)`, `(5, 6)`, `(6, 7)`, producing one line segment per pair.
- Completed verification 2/3: `D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE` is the broad PSO primitive family, while `D3D_PRIMITIVE_TOPOLOGY_LINELIST` is the specific command-list topology used for drawing.
- Completed verification 3/3: a line list needs two endpoint indices per edge, so 5 edges need 10 indices and a 12-edge cube needs 24.
- Added functionality: the cube shader now reads projection scale and depth mapping values from `DrawConstants` instead of hardcoded HLSL literals.
- Critical DirectX issue: C++ `DrawConstants` and the HLSL `cbuffer DrawConstants` must stay layout-compatible; otherwise the shader reads the wrong bytes for projection, depth, or tint values.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the per-draw projection-constants change.
- Completed verification 1/3: C++ writes raw constant-buffer bytes and HLSL reads those bytes using its declared cbuffer layout, so field order and compatible sizes must match.
- Completed verification 2/3: increasing `projection_scale` makes projected x/y larger for the same `world.z`, creating a zoom/larger-on-screen effect.
- Completed verification 3/3: `depth_bias` shifts the whole depth range, while `depth_scale` controls how strongly depth changes with distance.
- Added functionality: `directx_sandbox` now stores an object-to-clip transform as four `float4` rows in `DrawConstants`; the CPU builds those rows per draw, and the vertex shader transforms each local vertex with row dot-products.
- Critical DirectX issue: moving transform math into a matrix constant buffer centralizes the per-draw transform, but the C++ row layout and HLSL row reads must agree exactly.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the matrix constant-buffer change.
- Completed verification 1/3: each `dot(object_to_clip_rowN, local_position)` computes one clip-space component, and all four dot-products together perform the matrix-vector multiply.
- Completed verification 2/3: CPU C++ code builds the matrix rows per draw, while the shader applies them to vertices so per-draw position/rotation/projection can change without changing shader code.
- Completed verification 3/3: if CPU writes columns but HLSL reads rows, the shader effectively uses the wrong/transposed matrix, causing translation/projection terms to affect the wrong components such as `w`.
- Added functionality: `directx_sandbox` now builds the object-to-clip matrix from named CPU helpers: `make_model_matrix(...)`, `make_projection_matrix(...)`, and `multiply(projection, model)`.
- Critical DirectX issue: naming matrix stages makes the transform order explicit; with column-vector convention, `projection * model * local_position` applies model first and projection second.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the named matrix split.
- Completed verification 1/3: with `projection * model * local_position`, the rightmost matrix nearest the vector applies first, so model runs before projection.
- Completed verification 2/3: model matrix owns object placement transforms such as position/rotation/scale, while projection matrix owns projection/depth parameters such as projection scale, depth bias, and depth scale.
- Completed verification 3/3: a future view/camera matrix should apply after model and before projection, written as `projection * view * model * local_position` with this convention.
- Added functionality: `directx_sandbox` now builds a named CPU-side view matrix from camera position/yaw and composes the final transform as `projection * view * model`.
- Critical DirectX issue: the view matrix is the inverse of the camera's world transform, so moving the camera is represented by transforming world positions into camera/view space before projection.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the view-matrix change.
- Completed verification 1/3: the view matrix uses inverse camera motion; when the camera moves right, the scene shifts left in camera/view space, and yaw is inverted the same way.
- Completed verification 2/3: after `model` and before `view`, the vertex is in world space.
- Completed verification 3/3: model matrix changes per object/draw, while the camera/view matrix can stay shared across draws for the frame.
- Added functionality: `directx_sandbox` now separates shared `FrameConstants` camera/projection data from per-draw `ObjectConstants` model data and tint.
- Critical DirectX issue: camera/projection state is usually frame-level or camera-level data, while object transform and material/tint are draw-level data.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the shared camera constants split.
- Completed verification 1/3: `FrameConstants` is shared for both cube draws in the frame, while `ObjectConstants` differs per draw.
- Completed verification 2/3: when only camera yaw changes, the view matrix changes directly, and final per-draw `object_to_clip` matrices must be recomputed because they contain the view matrix.
- Completed verification 3/3: view/projection data is object-independent for the frame, so computing it once avoids repeated work and keeps frame state ownership clear.
- Added functionality: `directx_sandbox` now binds separate GPU constant buffers: frame/view-projection constants at root CBV slot `b1` and per-draw model/tint constants at root CBV slot `b0`.
- Critical DirectX issue: separating frame and draw CBVs lets shared camera/projection data be bound once per frame while each draw binds only its object-specific data.
- Build status: `cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the separate frame constant-buffer change.
- Completed verification 1/3: frame constants are bound once because they are shared for the frame, while draw constants are rebound in the draw loop because they can differ per draw call.
- Completed verification 2/3: the shader split still follows model, then view, then projection; model produces world position, and shared view/projection converts world to camera/clip space.
- Completed verification 3/3: when only the camera moves, the frame constant buffer needs new contents because view/view-projection changes, while unchanged object transforms and tint mean draw constants can stay the same.
- Added functionality: `directx_sandbox` now polls keyboard/mouse input each frame and updates persistent camera position/yaw before writing frame constants.
- Controls: `W/S` move forward/back, `A/D` strafe, `Q/E` move down/up, hold the left mouse button and move horizontally to yaw, and `R` resets the camera.
- Critical DirectX issue: input changes frame/camera state and therefore frame constants; it does not change mesh buffers or per-draw model/tint constants.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the keyboard/mouse camera movement change.
- Completed verification 1/3: pressing `W` changes camera/frame state, not mesh vertex/index buffers or per-draw object constants.
- Completed verification 2/3: moving forward uses `camera_yaw_radians_` because yaw changes the camera's forward direction, so the movement delta must be converted into world X/Z movement from the rotated camera basis.
- Completed verification 3/3: after input changes `camera_position_` or `camera_yaw_radians_`, the view matrix and resulting frame constant data must be rebuilt before drawing.
- Added functionality: `directx_sandbox` now draws filled indexed cube geometry with `D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST`, `D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE`, and 36 cube indices.
- Critical DirectX issue: a triangle list consumes indices in groups of three. The same vertex/index-buffer mechanism now assembles filled faces instead of line edges.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after the filled indexed cube change.
- Completed verification 1/3: in a triangle list, indices `0, 2, 1, 0, 3, 2` produce triangles `(0, 2, 1)` and `(0, 3, 2)`.
- Completed verification 2/3: the wireframe cube has 12 edges and uses 2 indices per edge, so it needs 24 indices; the filled cube has 6 faces, 2 triangles per face, and 3 indices per triangle, so it needs 36 indices.
- Completed verification 3/3: the PSO primitive topology type and command-list primitive topology must agree because they describe the same primitive family at different pipeline setup points; a line/triangle mismatch is invalid API state even if one driver appears to tolerate it.
- Added functionality: `directx_sandbox` now enables back-face culling with `D3D12_CULL_MODE_BACK`.
- Critical DirectX issue: back-face culling makes triangle winding meaningful. With culling enabled, triangles whose vertex order marks them as back-facing are discarded before pixel shading.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after enabling back-face culling.
- Completed verification 1/3: changing from `D3D12_CULL_MODE_NONE` to `D3D12_CULL_MODE_BACK` makes the rasterizer discard triangles facing away from the camera instead of drawing both sides.
- Completed verification 2/3: reversing one face's triangle index order flips its winding and therefore its facing direction; with back-face culling enabled, that can make the face be classified as back-facing and discarded.
- Completed verification 3/3: if a cube face disappears only when culling is enabled, inspect the face's index order/winding first because the face is likely being classified as back-facing.
- Added functionality: `directx_sandbox` now creates two graphics PSOs: one with `D3D12_CULL_MODE_BACK` and one with `D3D12_CULL_MODE_NONE`. Pressing `C` toggles which PSO is bound.
- Critical DirectX issue: rasterizer state is part of the PSO. The app cannot mutate cull mode inside an existing PSO at draw time; it must bind a PSO created with the desired rasterizer state.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after adding the culling PSO toggle.
- Completed verification 1/3: cull mode is immutable once a PSO is created, so the sample switches between two pre-created PSOs instead of mutating `CullMode` on one existing PSO before drawing.
- Completed verification 2/3: pressing `C` changes the bound PSO for the next draw; mesh vertex/index buffers and constant buffers do not need to change for this render-state toggle.
- Completed verification 3/3: two draws with the same mesh/constants but different culling PSOs can look the same for a closed cube viewed from outside, but differ when viewing inside the cube, with open geometry, or with wrong winding; back-face culling also avoids shading discarded back-facing triangles.
- Added functionality: `directx_sandbox` now adds a `normal` field to `Vertex`, adds a `NORMAL` input-layout element, duplicates the cube to 24 face vertices, and uses the normal as a debug face color in the shader.
- Critical DirectX issue: a cube corner position cannot be represented by one shared vertex once each face needs a different normal. The duplicated vertices can share the same position while carrying different face-local attributes.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after adding face normals to the vertex layout.
- Completed verification 1/3: the cube needs duplicated vertices for the same corner position because each face at that corner needs its own face normal, and one shared vertex can store only one normal value.
- Completed verification 2/3: `offsetof(Vertex, normal)` gives the byte offset from the start of one `Vertex` to its `normal` field; `sizeof(Vertex)` is the separate per-vertex stride.
- Completed verification 3/3: if the C++ vertex contains `normal` but the input layout omits the `NORMAL` element, the shader input `float3 normal : NORMAL` will not receive the vertex normal attribute correctly.
- Added functionality: `directx_sandbox` now adds a `uv` field to `Vertex`, adds a `TEXCOORD` input-layout element, assigns a 0-1 UV square to every cube face, and uses UVs as a debug tint in the shader.
- Critical DirectX issue: UVs are vertex attributes just like normals and colors. The CPU struct layout, input layout semantic/format/offset, and HLSL input semantic must agree for the shader to receive valid texture coordinates.
- Build status: `cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --build out\build\debug-directx --target directx_sandbox'` succeeds after adding UVs to the vertex layout.
- Restart note: renderer explanations should begin from the visible `.bmp` images and focus on crucial pixel/shading logic, not status summaries.

Current block contract:

- The renderer is practical: draw something visible every step or every other step.
- Blocks are logical units of added or inspected functionality, not random feature additions.
- Chat explanations should stay compact; give focused outside reading targets when background is useful.
- Verification questions should be short-answer friendly. Use more small questions when that tests understanding better than one long answer.
- Each active block has three verification questions unless the learner explicitly changes that rule.
- Do not ask verification questions immediately after giving lesson context. Wait until the learner explicitly asks for questions.
- When the learner asks for questions, ask them one at a time and preserve the active lesson/question number until all three are answered or explicitly skipped.
- Do not advance to a new lesson while a previous lesson's verification questions are incomplete, unless the learner explicitly says to skip the remaining questions.
- Use the learner's Unity shader/rendering intuition when helpful, especially for rasterization, interpolation, depth, transforms, textures, and pipelines.
- Priority 1 is actual understanding. Do not advance on autopilot just because code builds.

Previous graphics API block:

Previous block:

4.1/4.1 Indexed quad geometry
   - Goal: move from raw non-indexed triangle vertices to reusable indexed mesh data.
   - Visible result: `directx_sandbox.exe` clears blue, then draws two overlapping tinted quads. Each quad is assembled from the same four shared vertices and six indices. Existing per-draw constants still move, tint, and depth-sort the two draws.
   - Crucial code: `src/directx_sandbox.cpp` creates an upload-heap vertex buffer with four `Vertex` values, creates an upload-heap index buffer with six `std::uint16_t` indices, fills `D3D12_VERTEX_BUFFER_VIEW` and `D3D12_INDEX_BUFFER_VIEW`, binds both views before drawing, and calls `DrawIndexedInstanced(geometry_index_count, 1, 0, 0, 0)`.
   - Critical issue: the vertex buffer owns vertex attributes, while the index buffer owns triangle assembly order. The two-triangle quad uses indices `0, 1, 2, 0, 2, 3`, so vertices `0` and `2` are reused instead of duplicated.
   - C# comparison: this is the DirectX version of Unity mesh `vertices` plus `triangles`; DirectX makes the GPU buffer resources, index format, and binding calls explicit.
   - Reading targets: input assembler, index buffer view, `DXGI_FORMAT_R16_UINT`, triangle list, `DrawIndexedInstanced`, shared vertices.
   - Crucial snippets:

```cpp
constexpr std::uint16_t indices[]{
    0, 1, 2,
    0, 2, 3,
};
```

```cpp
index_buffer_view_.BufferLocation = index_buffer_->GetGPUVirtualAddress();
index_buffer_view_.SizeInBytes = sizeof(indices);
index_buffer_view_.Format = DXGI_FORMAT_R16_UINT;
```

```cpp
command_list_->IASetVertexBuffers(0, 1, &vertex_buffer_view_);
command_list_->IASetIndexBuffer(&index_buffer_view_);
command_list_->DrawIndexedInstanced(geometry_index_count, 1, 0, 0, 0);
```

   - Completed verification 1/3: the learner identified triangles `(0, 1, 2)` and `(0, 2, 3)`, with vertices `0` and `2` reused.
   - Completed verification 2/3: the learner identified that `DXGI_FORMAT_R16_UINT` gives DirectX the per-index element size/format, so it can step through the index buffer correctly.
   - Completed verification 3/3: the learner identified that the vertex buffer owns vertex attributes and the index buffer owns triangle assembly order.

Immediate graphics API block:

5.1/5.2 Resize-aware render targets
   - Goal: handle window-size changes without keeping stale swap-chain render-target views and depth buffers.
   - Visible result: `directx_sandbox.exe` keeps rendering after the window is resized. The swap-chain back buffers, depth texture, viewport, and scissor rectangle are rebuilt for the new client size.
   - Crucial code: `window_proc(...)` forwards `WM_SIZE` to `DirectXTriangleDemo::resize(...)`; `resize(...)` waits for the GPU, releases old back-buffer and depth resources, calls `swap_chain_->ResizeBuffers(...)`, recreates render-target views, recreates the depth-stencil resource, and updates viewport/scissor state.
   - Critical issue: swap-chain back buffers and the matching depth texture are size-dependent GPU resources. Resizing the window changes the required resource dimensions, so their views and viewport/scissor state must be rebuilt together.
   - C# comparison: this maps to Unity recreating or resizing render targets when the game view/window size changes, but DirectX makes the lifetime and rebinding explicit.
   - Reading targets: `WM_SIZE`, `IDXGISwapChain::ResizeBuffers`, render target view recreation, depth buffer recreation, viewport/scissor update, GPU idle/fence before resizing.
   - Crucial snippets:

```cpp
case WM_SIZE:
    if (active_demo != nullptr)
    {
        active_demo->resize(LOWORD(l_param), HIWORD(l_param));
    }
    return 0;
```

```cpp
wait_for_gpu();

for (ComPtr<ID3D12Resource>& render_target : render_targets_)
{
    render_target.Reset();
}
depth_stencil_.Reset();

swap_chain_->ResizeBuffers(frame_count, width, height, back_buffer_format, 0);
```

```cpp
current_width_ = width;
current_height_ = height;

create_render_targets();
create_depth_stencil();
update_viewport_and_scissor();
```

```cpp
viewport_.Width = static_cast<float>(current_width_);
viewport_.Height = static_cast<float>(current_height_);
scissor_rect_.right = static_cast<LONG>(current_width_);
scissor_rect_.bottom = static_cast<LONG>(current_height_);
```

   - Completed verification 1/3: the learner identified that old RTV/DSV resources and viewport/scissor state no longer match the resized client area, so the size-dependent buffers must be reset and recreated.
   - Completed verification 2/3: the learner identified that waiting prevents render-target and depth resources from being reset while they may still be used by the GPU queue.
   - Completed verification 3/3: the learner identified that viewport and scissor dimensions must be updated to match the new resized client area.

Immediate graphics API block:

5.2/5.2 Minimized-window resize guard
   - Goal: handle the zero-size `WM_SIZE` case separately from ordinary resizing.
   - Visible result: when the window is minimized, `directx_sandbox.exe` stops rendering temporarily instead of trying to resize GPU resources to width or height zero; when restored, rendering resumes after normal resize handling.
   - Crucial code: `resize(...)` checks `width == 0 || height == 0`, sets `is_minimized_ = true`, and returns before `ResizeBuffers(...)`; `render()` returns early while minimized.
   - Critical issue: minimized windows can report a zero-sized client area. A zero-width or zero-height swap-chain/depth-buffer resize is not a useful render target size, so the renderer should pause rendering until a real client size returns.
   - C# comparison: this maps to guarding against invalid render target sizes before allocating a `RenderTexture` or viewport-dependent buffer.
   - Reading targets: `WM_SIZE`, minimized windows, zero-size client area, render-loop pause, restore handling.
   - Crucial snippets:

```cpp
void render()
{
    if (is_minimized_)
    {
        return;
    }

    // Record and submit the normal frame.
}
```

```cpp
void resize(UINT width, UINT height)
{
    if (width == 0 || height == 0)
    {
        is_minimized_ = true;
        return;
    }

    is_minimized_ = false;
    // Normal resize path continues here.
}
```

```cpp
if (width == current_width_ && height == current_height_)
{
    return;
}
```

   - Current verification question 1/3: Why should `resize(...)` return early when `width == 0 || height == 0` instead of calling `ResizeBuffers(...)` with that size?
   - Completed verification 1/3: the learner identified that width or height zero means there is no actual area to draw to, so the renderer should return early and avoid drawing work.
   - Skipped/unverified 2/3: role of `is_minimized_` in `render()` versus only skipping `ResizeBuffers(...)`; learner requested skip because the part is basic.
   - Skipped/unverified 3/3: restore-path behavior after returning from minimized state; learner requested skip because the part is basic.

Immediate graphics API block:

6.1/6.2 Indexed cube wireframe
   - Goal: replace the flat indexed quad with a simple 3D indexed cube wireframe so the DirectX sample starts using reusable 3D mesh-style data.
   - Visible result: `directx_sandbox.exe` draws two animated cube outlines over the blue clear color, still using the resize-safe render loop.
   - Crucial code: `src/directx_sandbox.cpp` defines eight cube vertices, defines twenty-four 16-bit indices as twelve edge pairs, switches the input assembler to `D3D_PRIMITIVE_TOPOLOGY_LINELIST`, creates a line pipeline with `D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE`, and draws the indexed line list with `DrawIndexedInstanced(24, 1, 0, 0, 0)`.
   - Critical issue: changing from triangle-list quads to a cube wireframe changes both the geometry data and primitive topology. Indices no longer form groups of three triangles; in a line list, they form pairs of endpoints.
   - C# comparison: this maps to a Unity mesh or gizmo line draw where vertex data is shared and index pairs decide which points are connected.
   - Reading targets: line-list topology, indexed wireframe, cube vertices, model/view/projection transform, homogeneous clip space.
   - Crucial snippets:

```cpp
constexpr UINT geometry_index_count = 24;
```

```cpp
constexpr std::uint16_t indices[]{
    0, 1,
    1, 2,
    2, 3,
    3, 0,
    4, 5,
    5, 6,
    6, 7,
    7, 4,
    0, 4,
    1, 5,
    2, 6,
    3, 7,
};
```

```cpp
command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
command_list_->DrawIndexedInstanced(geometry_index_count, 1, 0, 0, 0);
```

```cpp
pipeline_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
```

```hlsl
const float3 rotated = float3(
    (input.position.x * c) + (input.position.z * s),
    input.position.y,
    (-input.position.x * s) + (input.position.z * c));
const float3 world = rotated + model_position;
const float inverse_z = 1.0 / world.z;

output.position = float4(world.x * inverse_z, world.y * inverse_z, 0.25 + (0.10 * inverse_z), 1.0);
```

   - Completed verification 1/3: after retry, the learner grouped line-list indices as `(4, 5)`, `(5, 6)`, `(6, 7)`, producing line segments.
   - Completed verification 2/3: the learner identified that the PSO stores the broader primitive type, while the command list sets the specific topology used by the draw.
   - Completed verification 3/3: after retry, the learner identified that line-list geometry needs two endpoint indices per edge; 5 edges require 10 indices, and a cube with 12 edges requires 24.

Immediate graphics API block:

6.2/6.2 Per-draw projection constants
   - Goal: make the cube's shader transform less hardcoded by passing projection scale/depth parameters as per-draw constants.
   - Visible result: `directx_sandbox.exe` still draws animated cube wireframes, but the shader now reads projection/depth tuning values from the constant buffer instead of using magic numbers directly in HLSL.
   - Crucial code: `DrawConstants` now includes `projection_scale`, `depth_bias`, and `depth_scale`; the HLSL cbuffer declares the same values in the same order; `update_draw_constants()` writes those values per draw; the vertex shader uses them when converting world position to clip-space position.
   - Critical issue: constant-buffer layout must match between C++ and HLSL. Adding shader parameters is not just adding HLSL fields; the CPU-side struct and writes must stay compatible with what the shader reads.
   - C# comparison: this maps to setting material/shader parameters from C# before drawing, but DirectX requires the constant-buffer memory layout and binding address to be explicit.
   - Reading targets: HLSL cbuffer packing, constant-buffer alignment, clip space, projection scale, CPU/GPU layout matching.
   - Crucial snippets:

```cpp
struct DrawConstants
{
    float position[3];
    float rotation_y_radians;
    float projection_scale;
    float depth_bias;
    float depth_scale;
    float padding;
    float color_tint[4];
};
```

```hlsl
cbuffer DrawConstants : register(b0)
{
    float3 model_position;
    float rotation_y_radians;
    float projection_scale;
    float depth_bias;
    float depth_scale;
    float draw_padding;
    float4 color_tint;
};
```

```cpp
write_draw_constants(0, DrawConstants{
    {-0.55f + (wave * 0.10f), 0.0f, 2.6f},
    rotation,
    1.10f,
    0.22f,
    0.10f,
    0.0f,
    {1.0f, 0.55f + (0.20f * (1.0f - wave)), 0.25f, 1.0f},
});
```

```hlsl
const float perspective_scale = projection_scale / world.z;
output.position = float4(
    world.x * perspective_scale,
    world.y * perspective_scale,
    depth_bias + (depth_scale / world.z),
    1.0);
```

   - Completed verification 1/3: the learner identified that the CPU passes raw struct bytes to the GPU, so the GPU can only interpret the fields correctly when order and data sizes match.
   - Completed verification 2/3: the learner identified the visual effect as zoom.
   - Completed verification 3/3: the learner identified `depth_bias` as the offset that shifts the depth range and `depth_scale` as the factor controlling how strongly depth changes with distance.

Previous graphics API block:

7.1/7.2 Matrix constant buffer
   - Goal: replace ad hoc shader-side rotation/projection constants with an explicit per-draw transform matrix.
   - Visible result: `directx_sandbox.exe` keeps drawing animated cube wireframes, but the vertex shader now transforms vertices using CPU-built object-to-clip matrix rows from the constant buffer.
   - Crucial code: `DrawConstants` stores `object_to_clip[4][4]` plus `color_tint`; `make_draw_constants(...)` builds four row vectors from per-draw position, Y rotation, projection scale, and depth mapping values; HLSL declares four `float4` rows and computes clip position with four `dot(...)` calls.
   - Critical issue: matrix layout and multiplication convention must match between C++ and HLSL, just like scalar/vector cbuffer fields.
   - C# comparison: this maps to Unity setting an object-to-clip or MVP matrix for a shader, but DirectX leaves the matrix construction and layout contract to application code.
   - Reading targets: row-major matrix rows, dot product transform, clip space, model/view/projection matrix, HLSL `mul` conventions.
   - Crucial snippets:

```cpp
struct DrawConstants
{
    float object_to_clip[4][4];
    float color_tint[4];
};
```

```hlsl
cbuffer DrawConstants : register(b0)
{
    float4 object_to_clip_row0;
    float4 object_to_clip_row1;
    float4 object_to_clip_row2;
    float4 object_to_clip_row3;
    float4 color_tint;
};
```

```hlsl
const float4 local_position = float4(input.position, 1.0);

output.position = float4(
    dot(object_to_clip_row0, local_position),
    dot(object_to_clip_row1, local_position),
    dot(object_to_clip_row2, local_position),
    dot(object_to_clip_row3, local_position));
```

```cpp
constants.object_to_clip[0][0] = p * c;
constants.object_to_clip[0][2] = p * s;
constants.object_to_clip[0][3] = p * tx;

constants.object_to_clip[3][0] = -s;
constants.object_to_clip[3][2] = c;
constants.object_to_clip[3][3] = tz;
```

   - Completed verification 1/3: after retries, the learner identified that row dot-products compute clip-space components and together form a matrix-vector multiply.
   - Completed verification 2/3: after retry, the learner identified that CPU code builds the matrix rows and the shader uses them to apply position/transform behavior.
   - Completed verification 3/3: the learner identified that mismatched row/column interpretation effectively uses a transposed/wrong matrix, moving terms such as translation into the wrong component.

Immediate graphics API block:

7.2/7.2 Named model/projection split
   - Goal: make the CPU-side matrix construction readable as stages instead of one hand-expanded object-to-clip formula.
   - Visible result: `directx_sandbox.exe` still draws the animated cube wireframes, but the CPU now builds the transform as `projection * model`.
   - Crucial code: `make_model_matrix(...)` builds local-to-world rotation/translation rows; `make_projection_matrix(...)` builds the simple clip/projection rows; `multiply(projection, model)` combines them into the same `object_to_clip` rows consumed by the shader.
   - Critical issue: transform order matters. With the row-dot/column-vector convention used here, `projection * model * local_position` applies model first, then projection.
   - C# comparison: this maps to composing matrices before setting a shader parameter in Unity, such as `projection * view * model`, while keeping the shader as a generic matrix consumer.
   - Reading targets: matrix composition order, model matrix, projection matrix, column-vector convention, object/local space vs clip space.
   - Crucial snippets:

```cpp
Mat4 make_model_matrix(const TransformConstants& transform)
{
    return Mat4{{
        {c, 0.0f, s, tx},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, tz},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}
```

```cpp
Mat4 make_projection_matrix(const TransformConstants& transform)
{
    return Mat4{{
        {transform.projection_scale, 0.0f, 0.0f, 0.0f},
        {0.0f, transform.projection_scale, 0.0f, 0.0f},
        {0.0f, 0.0f, transform.depth_bias, transform.depth_scale},
        {0.0f, 0.0f, 1.0f, 0.0f},
    }};
}
```

```cpp
const Mat4 model = make_model_matrix(transform);
const Mat4 projection = make_projection_matrix(transform);
const Mat4 object_to_clip = multiply(projection, model);
```

   - Completed verification 1/3: after retry, the learner identified that the written matrix order is evaluated from the vector side: local position, then model, then projection.
   - Completed verification 2/3: after retry, the learner bucketed position/rotation/scale into model and projection scale/depth bias/depth scale into projection.
   - Completed verification 3/3: the learner identified the application order as model, then view, then projection.

Previous graphics API block:

7.2/7.2 Named model/projection split
   - Goal: make the CPU-side matrix construction readable as stages instead of one hand-expanded object-to-clip formula.
   - Visible result: `directx_sandbox.exe` still draws the animated cube wireframes, but the CPU now builds the transform as `projection * model`.
   - Crucial code: `make_model_matrix(...)` builds local-to-world rotation/translation rows; `make_projection_matrix(...)` builds the simple clip/projection rows; `multiply(projection, model)` combines them into the same `object_to_clip` rows consumed by the shader.
   - Critical issue: transform order matters. With the row-dot/column-vector convention used here, `projection * model * local_position` applies model first, then projection.
   - C# comparison: this maps to composing matrices before setting a shader parameter in Unity, such as `projection * view * model`, while keeping the shader as a generic matrix consumer.
   - Reading targets: matrix composition order, model matrix, projection matrix, column-vector convention, object/local space vs clip space.
   - Completed verification 1/3: after retry, the learner identified that the written matrix order is evaluated from the vector side: local position, then model, then projection.
   - Completed verification 2/3: after retry, the learner bucketed position/rotation/scale into model and projection scale/depth bias/depth scale into projection.
   - Completed verification 3/3: the learner identified the application order as model, then view, then projection.

Immediate graphics API block:

8.1/8.2 Camera/view matrix
   - Goal: separate object placement from camera placement by adding a named view matrix.
   - Visible result: `directx_sandbox.exe` keeps drawing cube wireframes, but camera movement is now represented as view transform data instead of being baked into object positions.
   - Crucial code: `CameraConstants` stores camera position and yaw; `make_view_matrix(...)` builds a world-to-view transform using the inverse camera translation/yaw; `make_draw_constants(...)` composes `projection * view * model` and copies the final rows into the constant buffer.
   - Critical issue: a view matrix transforms world-space positions into camera/view space, usually using the inverse of the camera's world transform.
   - C# comparison: this maps to Unity's camera view matrix between object-to-world and projection.
   - Reading targets: view matrix, inverse camera transform, world space, camera/view space, `projection * view * model`.
   - Crucial snippets:

```cpp
struct CameraConstants
{
    float position[3];
    float yaw_radians;
};
```

```cpp
Mat4 make_view_matrix(const CameraConstants& camera)
{
    const float s = std::sin(-camera.yaw_radians);
    const float c = std::cos(-camera.yaw_radians);
    const float tx = -camera.position[0];
    const float ty = -camera.position[1];
    const float tz = -camera.position[2];

    return Mat4{{
        {c, 0.0f, s, (c * tx) + (s * tz)},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, (-s * tx) + (c * tz)},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}
```

```cpp
const Mat4 model = make_model_matrix(transform);
const Mat4 view = make_view_matrix(camera);
const Mat4 projection = make_projection_matrix(transform);
const Mat4 object_to_clip = multiply(multiply(projection, view), model);
```

   - Completed verification 1/3: the learner identified that view transform is inverse camera motion, such as the world shifting left when the camera moves right.
   - Completed verification 2/3: the learner identified the intermediate coordinate space as world space.
   - Completed verification 3/3: the learner identified model matrix as per-object and camera/view matrix as shared for the frame.

Previous graphics API block:

8.1/8.2 Camera/view matrix
   - Goal: separate object placement from camera placement by adding a named view matrix.
   - Visible result: `directx_sandbox.exe` keeps drawing cube wireframes, but camera movement is now represented as view transform data instead of being baked into object positions.
   - Crucial code: `CameraConstants` stores camera position and yaw; `make_view_matrix(...)` builds a world-to-view transform using the inverse camera translation/yaw; `make_draw_constants(...)` composes `projection * view * model` and copies the final rows into the constant buffer.
   - Critical issue: a view matrix transforms world-space positions into camera/view space, usually using the inverse of the camera's world transform.
   - Completed verification 1/3: the learner identified that view transform is inverse camera motion, such as the world shifting left when the camera moves right.
   - Completed verification 2/3: the learner identified the intermediate coordinate space as world space.
   - Completed verification 3/3: the learner identified model matrix as per-object and camera/view matrix as shared for the frame.

Immediate graphics API block:

8.2/8.2 Shared camera constants
   - Goal: separate per-frame camera/projection data from per-draw object data in the CPU code.
   - Visible result: `directx_sandbox.exe` keeps drawing the same cube wireframes, but the code now distinguishes frame-level camera/projection data from per-object model/tint data.
   - Crucial code: `FrameConstants` stores camera and projection/depth parameters; `ObjectConstants` stores object position and rotation; `update_draw_constants()` creates one shared `frame` value and passes it to both draw writes; `make_draw_constants(...)` combines shared frame data with each object's model matrix.
   - Critical issue: cameras and projections normally change once per frame, while model matrices and materials usually vary per draw.
   - C# comparison: this maps to Unity camera matrices being shared frame/camera state while object-to-world/material values vary per renderer.
   - Reading targets: frame constants, per-draw constants, camera constants, render state ownership, draw-call data.
   - Crucial snippets:

```cpp
struct ObjectConstants
{
    float position[3];
    float rotation_y_radians;
};
```

```cpp
struct FrameConstants
{
    CameraConstants camera;
    float projection_scale;
    float depth_bias;
    float depth_scale;
};
```

```cpp
const FrameConstants frame{
    CameraConstants{
        {0.0f, 0.0f, -0.35f},
        wave * 0.12f,
    },
    1.15f,
    0.25f,
    0.10f,
};
```

```cpp
const Mat4 model = make_model_matrix(object);
const Mat4 view = make_view_matrix(frame.camera);
const Mat4 projection = make_projection_matrix(frame);
const Mat4 object_to_clip = multiply(multiply(projection, view), model);
```

   - Completed verification 1/3: the learner identified `FrameConstants` as shared per frame and `ObjectConstants` as different per draw.
   - Completed verification 2/3: after clarifying "stale" as outdated, the learner identified that view changes directly and `object_to_clip` must be recomputed because it contains view.
   - Completed verification 3/3: the learner identified that view/projection data is object-independent and the same for the frame.

Next graphics API block:

9.1/9.2 Separate frame constant buffer
   - Goal: mirror the CPU frame/draw split on the GPU side by binding shared frame data separately from per-draw object data.
   - Visible result: `directx_sandbox.exe` keeps drawing the same cube wireframes, but the root signature and bindings now separate frame constants from draw constants.
   - Crucial code: the root signature has two root CBVs; HLSL reads `DrawConstants : register(b0)` for model/tint and `FrameConstants : register(b1)` for view-projection rows; `render()` binds the frame CBV once before the loop and binds the draw CBV inside the loop.
   - Critical issue: once frame data is shared across many draws, binding it once per frame and binding smaller per-draw data per object better matches real renderer organization.
   - C# comparison: this maps to camera/global shader constants versus per-renderer material/object constants.
   - Reading targets: root CBV slots, frame constants, draw constants, `b0`/`b1` shader registers, global shader parameters.
   - Crucial snippets:

```cpp
D3D12_ROOT_PARAMETER root_parameters[2]{};
root_parameters[0].Descriptor.ShaderRegister = 0; // draw constants
root_parameters[1].Descriptor.ShaderRegister = 1; // frame constants
```

```hlsl
cbuffer DrawConstants : register(b0)
{
    float4 model_row0;
    float4 model_row1;
    float4 model_row2;
    float4 model_row3;
    float4 color_tint;
};

cbuffer FrameConstants : register(b1)
{
    float4 view_projection_row0;
    float4 view_projection_row1;
    float4 view_projection_row2;
    float4 view_projection_row3;
};
```

```cpp
command_list_->SetGraphicsRootConstantBufferView(1, frame_constant_buffer_->GetGPUVirtualAddress());

for (const UINT draw_index : draw_order)
{
    command_list_->SetGraphicsRootConstantBufferView(0, draw_constant_base + draw_index * draw_constant_stride);
    command_list_->DrawIndexedInstanced(geometry_index_count, 1, 0, 0, 0);
}
```

   - Completed verification 1/3: the learner identified frame constants as per-frame data and draw constants as per-draw-call data.
   - Completed verification 2/3: the learner identified the model -> view -> projection sequence and the role of world, camera/view, and projection stages.
   - Completed verification 3/3: the learner identified that camera movement updates frame constants while unchanged object transforms and tint leave draw constants unchanged.

Remaining DirectX chapter outline:

10. Camera controls and input
   - Goal: make frame-level camera constants visibly useful instead of only animated by code.
   - Add simple key-driven movement first; mouse look can come later if it distracts from the DirectX concepts.
   - Keep camera state frame-level and rebuild view/projection from it.
   - Short checks: explain why camera movement updates frame constants, not mesh vertices or per-draw object constants.

11. Solid indexed mesh
   - Goal: move from wireframe line-list cube to filled triangle-list geometry.
   - Draw: filled indexed cube or simple solid mesh.
   - Topics: triangle-list topology, cube indices, depth testing, winding order, culling, face visibility.
   - Reading targets: `D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST`, front/back faces, culling, indexed cube mesh.
   - Short checks: explain how three indices form one triangle, why winding matters, and why depth/culling bugs can make faces disappear.

12. Mesh vertex layout
   - Goal: make vertex data explicit enough for lighting and texturing.
   - Extend the input layout beyond position/color with normals and UVs.
   - Important cube rule: a lit or textured cube usually cannot use only eight shared vertices, because each face needs its own normal and UVs. Use duplicated face vertices when attributes differ by face.
   - Topics: input layout expansion, vertex stride, `offsetof(...)`, semantic names, duplicated vertices for hard edges.
   - Reading targets: vertex attributes, normals, UV coordinates, hard-edge normals, input assembler layout.
   - Short checks: explain why one position can need multiple vertices when normal or UV data differs per face.

13. Basic lighting in HLSL
   - Goal: move the CPU renderer's simple lighting idea into GPU shader code.
   - Draw: solid mesh with directional diffuse lighting.
   - Topics: normal attributes, normalized light direction, Lambert diffuse, vertex vs pixel lighting, material/tint constants.
   - Reading targets: HLSL vector math, Lambert diffuse, normal interpolation, vertex shader vs pixel shader work.
   - Short checks: explain why normals are directions rather than positions, and why surfaces facing away from the light become darker.

14. Default-heap geometry upload
   - Goal: stop keeping static vertex/index buffers in long-lived upload heaps.
   - Move static geometry into default-heap GPU resources using temporary upload resources and copy commands.
   - Topics: upload heap vs default heap, copy destination state, vertex/index buffer state, resource barriers, command submission for uploads.
   - Reading targets: `D3D12_HEAP_TYPE_DEFAULT`, `D3D12_HEAP_TYPE_UPLOAD`, `CopyBufferRegion`, resource states.
   - Short checks: explain why default-heap resources are preferred for static GPU data and why upload resources must stay alive until the copy finishes.

15. Texture resource and sampler
   - Goal: add the first shader-readable GPU resource.
   - Draw: procedural checker texture on one face or cube.
   - Topics: texture resource, upload staging, shader resource view, descriptor heap, sampler, UV input, root signature changes.
   - Reading targets: SRV, sampler, descriptor heap, texture upload, texture sampling in HLSL.
   - Short checks: trace a texel from CPU-generated data through upload, SRV binding, pixel shader sampling, and render-target output.

16. Renderer organization pass
   - Goal: keep the sandbox understandable after buffers, constants, textures, and descriptors exist.
   - Separate device/window/frame resources from mesh, material, texture, and draw-call data.
   - Make ownership boundaries explicit before adding more features.
   - Topics: frame resources, mesh resources, material resources, descriptor ownership, draw item data.
   - Reading targets: renderer resource ownership, draw item, material, frame resource.
   - Short checks: decide whether a value belongs to the device, frame, mesh, material, texture, or draw call.

17. Multi-frame resource safety
   - Goal: replace the simple full-GPU wait after every present with explicit per-frame resource tracking.
   - Avoid overwriting command allocators or constant buffers still in use by the GPU.
   - Topics: frame resources, fence values per frame, constant-buffer ring or per-frame copies, command allocator reuse rules.
   - Reading targets: D3D12 frame resources, fences, CPU/GPU synchronization, swap-chain buffering.
   - Short checks: explain why the CPU cannot freely overwrite mapped constants or reset an allocator until the GPU has finished the frame that uses them.

Completed graphics API blocks:

- 16.1/16.3 Renderer ownership inventory
  - Completed verification 1/3: the learner corrected the wording distinction between current concrete owner and logical renderer bucket. Current concrete owner is `DirectXTriangleDemo`; logical buckets are the intended renderer groupings.
  - Completed verification 2/3: the learner explained that draw constants do not belong in `MeshGeometry` because mesh geometry is reusable object-space data, while draw constants are per-instance/per-draw transform and tint data.
  - Completed verification 3/3: the learner explained that two draw items can share the same `MeshGeometry` while using different draw-constant slots for different model matrices and tints.

- 16.2/16.3 Draw item list
  - Goal: make the render loop consume explicit draw items instead of constructing draw order and mesh lookup arrays inside `render()`.
  - Added functionality: `DrawItem` now records which mesh to draw and which draw-constant slot belongs to that draw. `DirectXTriangleDemo` owns a small `draw_items_` array for the scene.
  - Visible result: `directx_sandbox.exe` should still draw the same textured, lit cube and pyramid. The draw order remains cube first, pyramid second.
  - Crucial code: `DrawItem` stores a non-owning pointer to reusable `MeshGeometry` plus the draw constant index. `create_scene_draw_items()` fills the draw list after the mesh resources are created. `render()` loops over `draw_items_`.
  - Critical issue: a draw item is not the mesh and does not own mesh GPU buffers. It is a render-list entry that says "draw this mesh using this per-draw constant slot."
  - C# comparison: this is like one Unity `Mesh` asset being referenced by multiple renderers. The renderer/draw item chooses transform/material-style data; the mesh asset remains reusable geometry.
  - Reading targets: draw item, render list, mesh instance, per-object constants, non-owning pointer/reference.
  - Crucial snippets:

```cpp
struct DrawItem
{
    const MeshGeometry* mesh = nullptr;
    UINT draw_constant_index = 0;
};
```

```cpp
void create_scene_draw_items()
{
    draw_items_[0] = DrawItem{&cube_mesh_, 0};
    draw_items_[1] = DrawItem{&pyramid_mesh_, 1};
}
```

```cpp
for (const DrawItem& draw_item : draw_items_)
{
    const MeshGeometry& mesh = *draw_item.mesh;
    command_list_->IASetVertexBuffers(0, 1, &mesh.vertex_buffer_view);
    command_list_->IASetIndexBuffer(&mesh.index_buffer_view);
    command_list_->SetGraphicsRootConstantBufferView(
        0,
        draw_constant_base +
            (static_cast<D3D12_GPU_VIRTUAL_ADDRESS>(draw_item.draw_constant_index) * draw_constant_stride));
    command_list_->DrawIndexedInstanced(mesh.index_count, 1, 0, 0, 0);
}
```

  - Explanation: before this block, the render loop had two local arrays: draw order and mesh lookup. That hid the idea that "what to draw" is its own logical list. With `DrawItem`, the mesh stays reusable, while the draw item picks a mesh and a draw-constant slot. This makes it easier to add more objects later without adding more special-case render-loop code.
  - What this block proves: draw order, mesh choice, and per-draw constants belong together as draw item data. Mesh buffers remain separate because many draw items can reference the same mesh.
  - Completed verification 1/2: the learner identified that `DrawItem` stores the draw-constant index and points at a mesh.
  - Completed verification 2/2: the learner explained that a pointer keeps `DrawItem` lightweight and preserves one shared mesh as the source of truth.

Completed graphics API block:

- 16.3/16.3 Frame resources bucket
  - Goal: make the frame-resource ownership bucket concrete in code.
  - Added functionality: `FrameResources` now owns the frame constant buffer `ComPtr` and the mapped CPU pointer for writing frame constants.
  - Visible result: `directx_sandbox.exe` should still draw the same textured, lit cube and pyramid. This is an ownership refactor, not a visual change.
  - Crucial code: `DirectXTriangleDemo` owns one `FrameResources frame_resources_` instance. That instance owns `frame_constant_buffer` and `frame_constants`.
  - Critical issue: a struct declaration owns nothing by itself. Ownership starts when an object instance exists, and that instance has members such as `ComPtr<ID3D12Resource>`.
  - C# comparison: this is similar to having a small `FrameResources` object that holds camera/global shader buffer state. The DirectX difference is that the `ComPtr` manages a native GPU resource handle and the mapped pointer is a CPU address into upload memory.
  - Reading targets: frame resource, `ComPtr` ownership, mapped upload buffer, constant buffer lifetime, CPU pointer versus GPU virtual address.
  - Crucial snippets:

```cpp
struct FrameResources
{
    ComPtr<ID3D12Resource> frame_constant_buffer;
    std::uint8_t* frame_constants = nullptr;
};
```

```cpp
FrameResources frame_resources_;
```

```cpp
throw_if_failed(
    device_->CreateCommittedResource(
        &heap_properties,
        D3D12_HEAP_FLAG_NONE,
        &buffer_desc,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&frame_resources_.frame_constant_buffer)),
    "Failed to create frame constant buffer.");

constexpr D3D12_RANGE read_range{0, 0};
void* mapped_data = nullptr;
throw_if_failed(
    frame_resources_.frame_constant_buffer->Map(0, &read_range, &mapped_data),
    "Failed to map frame constant buffer.");
frame_resources_.frame_constants = static_cast<std::uint8_t*>(mapped_data);
```

```cpp
command_list_->SetGraphicsRootConstantBufferView(
    1,
    frame_resources_.frame_constant_buffer->GetGPUVirtualAddress());
```

```cpp
const FrameShaderConstants constants = make_frame_shader_constants(frame);
std::memcpy(frame_resources_.frame_constants, &constants, sizeof(constants));
```

  - Explanation: this block turns the earlier logical bucket into a real object. `DirectXTriangleDemo` still owns the whole demo, but the frame constant buffer state is no longer two loose members next to unrelated texture, mesh, and draw data. The frame-resource object groups the GPU resource and the mapped CPU pointer because those two values describe the same frame constant-buffer allocation.
  - What this block proves: a renderer organization pass does not have to change visuals. Moving related members together can make ownership and later multi-frame expansion easier to reason about.
  - Completed verification 1/2: the learner identified that `DirectXTriangleDemo` owns `frame_resources_`, and `frame_resources_` owns `frame_constant_buffer`.
  - Completed verification 2/2: the learner explained that `frame_constant_buffer` is the D3D12 resource and `frame_constants` is the mapped pointer to bytes in that same buffer.

Completed graphics API block:

- 17.1/17.3 Per-frame resource slots
  - Added functionality: `FrameResources` now owns both the command allocator and frame constant buffer state. `DirectXTriangleDemo` owns `std::array<FrameResources, frame_count> frame_resources_`, and render/upload code asks for `current_frame_resources()` using `frame_index_`.
  - Completed verification 1/2: the learner explained that recorded commands and frame constants are both part of constructing the same frame, so their reuse and lifetime should be tied to the same buffered frame slot.
  - Completed verification 2/2: the learner identified that each frame slot needs a fence value before the renderer can skip the full GPU wait after every present.
  - Extra check passed: when `frame_index_ == 1`, the learner identified `frame_resources_[1].command_allocator` and `frame_resources_[1].frame_constant_buffer` as the selected slot resources.

Completed graphics API block:

- 17.2/17.3 Per-frame fence values
  - Goal: replace the normal full-GPU wait after every present with a per-frame-slot wait only when the CPU is about to reuse that slot.
  - Added functionality: `FrameResources` now stores `fence_value`. `render()` waits for the current frame slot before resetting its allocator or overwriting its frame constants, signals that slot after submitting command lists, presents, then advances `frame_index_`.
  - Visible result: `directx_sandbox.exe` should still draw the same textured, lit cube and pyramid. The timing behavior changes: the CPU is no longer forced to fully drain the GPU after every present during normal rendering.
  - Crucial code: `next_fence_value_` is the monotonic counter for new fence signals; each frame slot remembers the fence value from the last submission that used it.
  - Critical issue: the fence value belongs to the frame slot, not just to the renderer globally. The CPU only needs to wait when it is about to reuse a frame slot whose previous GPU work has not completed.
  - C# comparison: this is similar to tracking whether a pooled per-frame object is still in use before writing into it again. DirectX makes the "still in use by the GPU" check explicit through fences.
  - Reading targets: D3D12 fence, `ID3D12CommandQueue::Signal`, `ID3D12Fence::GetCompletedValue`, `SetEventOnCompletion`, command allocator reset rule.
  - Crucial snippets:

```cpp
struct FrameResources
{
    ComPtr<ID3D12CommandAllocator> command_allocator;
    ComPtr<ID3D12Resource> frame_constant_buffer;
    std::uint8_t* frame_constants = nullptr;
    std::uint64_t fence_value = 0;
};
```

```cpp
void wait_for_current_frame_resources()
{
    const std::uint64_t value_to_wait_for = current_frame_resources().fence_value;
    if (value_to_wait_for != 0)
    {
        wait_for_fence_value(value_to_wait_for);
    }
}
```

```cpp
void signal_current_frame_resources()
{
    FrameResources& frame_resources = current_frame_resources();
    frame_resources.fence_value = next_fence_value_;
    throw_if_failed(command_queue_->Signal(fence_.Get(), frame_resources.fence_value), "Failed to signal frame fence.");
    ++next_fence_value_;
}
```

```cpp
wait_for_current_frame_resources();

throw_if_failed(
    current_frame_resources().command_allocator->Reset(),
    "Failed to reset command allocator.");
```

```cpp
command_queue_->ExecuteCommandLists(1, command_lists);

signal_current_frame_resources();
throw_if_failed(swap_chain_->Present(1, 0), "Failed to present swap chain.");
frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
```

  - Explanation: the old render path submitted work, presented, then immediately called `wait_for_gpu()`, which prevented the CPU from getting ahead at all. The new path records which fence value belongs to the frame slot that was just submitted. On a later frame, before that same slot is reused, the CPU checks whether the GPU has reached that slot's fence value. If not, it waits only then.
  - What this block proves: per-frame resources and per-frame fence values work together. The resource slot tells the CPU what it wants to reuse; the fence value tells the CPU whether the GPU is finished with the previous use of that slot.
  - Conservative waits retained: startup geometry/texture uploads, resize, and shutdown still use `wait_for_gpu()` as full-drain safety points.
  - Build status: `debug-directx --target directx_sandbox` passes after the per-frame fence-value change.
  - Completed verification 1/3: the learner explained that `wait_for_current_frame_resources()` checks whether previous GPU work using the slot is done before reusing resources for the next frame.
  - Completed verification 2/3: the learner explained that each frame slot stores its own fence value as a unique marker for when that slot is complete and ready for reuse.
  - Completed verification 3/3: the learner explained that full GPU drains are acceptable for rare resize, shutdown, and startup upload paths because they are not the per-frame hot path.

Completed graphics API block:

- 17.3/17.3 Per-frame draw constants
  - Goal: close the remaining constant-buffer reuse gap by making per-draw constants frame-local too.
  - Added functionality: `FrameResources` now owns `draw_constant_buffer` and `draw_constants` in addition to the command allocator, frame constant buffer, mapped frame pointer, and fence value. Draw constants are allocated per frame slot and bound from `current_frame_resources()`.
  - Visible result: `directx_sandbox.exe` should still draw the same textured, lit cube and pyramid.
  - Crucial code: `create_draw_constant_buffers()` creates one draw constant upload buffer per frame slot; `write_draw_constants()` writes into the current frame slot; the render loop binds the current frame slot's draw constant buffer.
  - Critical issue: per-frame fencing only protects resources that are actually inside the per-frame slot. A single global draw constant upload buffer could still be overwritten while the GPU reads draw constants from a previous frame.
  - C# comparison: this is like double-buffering the per-object constant data used by renderers. The mesh can be shared, but mutable per-frame/per-draw data needs a frame-local copy.
  - Reading targets: per-frame constant buffer, upload heap mapping, draw constants, CPU/GPU overlap, double-buffered dynamic data.
  - Crucial snippets:

```cpp
struct FrameResources
{
    ComPtr<ID3D12CommandAllocator> command_allocator;
    ComPtr<ID3D12Resource> frame_constant_buffer;
    ComPtr<ID3D12Resource> draw_constant_buffer;
    std::uint8_t* frame_constants = nullptr;
    std::uint8_t* draw_constants = nullptr;
    std::uint64_t fence_value = 0;
};
```

```cpp
void create_draw_constant_buffers()
{
    for (FrameResources& frame_resources : frame_resources_)
    {
        create_draw_constant_buffer(frame_resources);
    }
}
```

```cpp
const D3D12_GPU_VIRTUAL_ADDRESS draw_constant_base =
    current_frame_resources().draw_constant_buffer->GetGPUVirtualAddress();
```

```cpp
std::memcpy(
    current_frame_resources().draw_constants + (static_cast<std::size_t>(draw_index) * draw_constant_stride),
    &constants,
    sizeof(constants));
```

  - Explanation: after 17.2, frame constants were safe because they lived in the frame slot selected by `frame_index_`, but draw constants were still global mutable upload data. This block gives each frame slot its own draw constant buffer, so all shader constants written every frame are protected by the same per-frame fence check.
  - What this block proves: multi-frame safety is about every mutable GPU-visible resource, not only command allocators. If CPU code rewrites an upload buffer each frame, that buffer needs either per-frame storage or another synchronization rule.
  - Build status: `debug-directx --target directx_sandbox` passes after moving draw constants into `FrameResources`.
  - Completed verification 1/3: the learner identified that a global draw constant buffer was shared by in-flight frames, allowing CPU writes to overwrite constants still being read by the GPU.
  - Completed verification 2/3: the learner explained that the current slot's fence must be checked and, if necessary, waited for before reusing its mapped constants.
  - Completed verification 3/3: the learner connected frame resources and draw constants to the same lifetime; the explanation clarified that the GPU binding must point to the same allocation just written by the CPU.

Completed graphics API block:

- 18.1/18.3 Per-draw UV tiling
  - Added functionality: each draw now carries UV scale and offset in its frame-local `DrawConstants`. The vertex shader transforms mesh UVs before interpolation and texture sampling.
  - Visible result: the cube uses the original 1x1 UV range. The pyramid uses 3 repeats in U and 2 in V across its original UV range, making its checker pattern denser. Its triangular faces show the portion covered by their UV triangles. Press `T` to compare against 1x1 on the same pyramid.
  - Crucial code: `update_draw_constants()` supplies each object's UV transform; `make_draw_constants()` copies it into the CPU struct; `write_draw_constants()` writes the selected frame slot; `vertex_main()` applies the transform; `pixel_main()` samples the existing shared checker texture.
  - Crucial snippets:

```cpp
float uv_scale_offset[4]; // U scale, V scale, U offset, V offset.
// Cube: {1, 1, 0, 0}; pyramid: {3, 2, 0, 0} when tiling is enabled.
```

```hlsl
output.uv = input.uv * uv_scale_offset.xy + uv_scale_offset.zw;
```

  - Explanation: scaling a 0..1 U range by 3 produces 0..3. The existing WRAP sampler repeats the texture at integer boundaries. Offset translates the sampling coordinates. Mesh vertices and the shared texture/SRV remain reusable; draw constants choose how each object samples that texture.
  - Layout: matching C++ `float[4]` and HLSL `float4` fields start at byte 80. Static assertions check the C++ offset and 96-byte total size. Each draw still occupies a 256-byte-aligned constant-buffer slot.
  - Unity comparison: this is the same scale-and-offset formula used by material texture tiling/offset. Here the C++ code explicitly copies the values into a fenced upload buffer and binds its GPU address.
  - Demo cases: cube identity transform proves the original mapping; pyramid 3x2 proves independent per-draw repetition; `T` returns the pyramid to identity for direct comparison. A source comment describes the zero-scale experiment: `{0, 0, 0.25f, 0.25f}` samples one texture location everywhere, although lighting can still vary. Zero scale is valid and collapses the UV mapping.
  - Reading targets: [D3D12 texture address modes](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_texture_address_mode), [HLSL constant packing](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-packing-rules), UV scale/offset, interpolated texture coordinates.
  - Build status: `cmake --build --preset debug-directx --target directx_sandbox` passes. Embedded vertex/pixel shader compilation is checked separately with FXC (`vs_5_0` / `ps_5_0`).
  - Runtime status: visual output and the `T` toggle have not been verified in a running window during this block.
  - Completed verification 1/3: the learner explained that U scale 3 fits three repeats into the original surface span, making each repeat one-third as wide along U.
  - Completed verification 2/3: the learner traced `uv_scale_offset` through `DrawConstants`, the per-draw GPU address/stride binding at `b0`, and the vertex shader UV transform. Clarification: initialization allocates buffers; the render path writes the current values.
  - Completed verification 3/3: after working through the zero-scale calculation, the learner identified UV `(0.25, 0.75)` and explained that sampling one location everywhere gives a uniform texture color. Lighting may still vary across faces.
  - Verification status: 3/3 passed.

Completed graphics API block:

- 18.2/18.3 Sampler address modes
  - Added functionality: the root signature now contains two static point samplers, WRAP at `s0` and CLAMP at `s1`. A per-draw `use_clamp_sampler` flag selects the sample operation in `pixel_main()`.
  - Visible result: the pyramid starts with CLAMP and 3x2 UV scale. Beyond the original 0..1 texture square, edge texels extend into stripes, with a constant corner color where both coordinates exceed 1. Press `M` to return to repeated checkers using WRAP; press again to restore CLAMP. Lighting/tint still modulate the sampled color.
  - Crucial code: `create_textured_lit_mesh_pipeline()` installs both samplers once; `update_camera_from_input()` handles `M`; `update_draw_constants()` passes false for the cube and the selected mode for the pyramid; `write_draw_constants()` uploads that flag with the other constants into the current fenced frame slot.
  - Key distinction: UV scale/offset determines the coordinates. Address mode determines which texture locations are used when those coordinates go outside 0..1. Switching `M` changes the sampler choice without changing the UV transform or the texture pixels. Both samplers use point filtering, which is kept fixed for this comparison.
  - Crucial snippets:

```cpp
samplers[1].ShaderRegister = 1;
samplers[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
samplers[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
```

```hlsl
if (use_clamp_sampler != 0)
    sampled_color = checker_texture.Sample(clamp_sampler, input.uv);
else
    sampled_color = checker_texture.Sample(wrap_sampler, input.uv);
```

  - Explanation: WRAP repeats each unit interval; conceptually U=1.25 addresses U=0.25 and U=-0.25 addresses U=0.75. CLAMP holds coordinates below 0 at the first edge and above 1 at the last edge. Thus U=1.25 addresses the U=1 edge, while U=-0.25 addresses the U=0 edge. U and V are handled independently. These rules affect texture lookup, not geometry or rasterizer clipping.
  - Static sampler lifetime: both descriptions become part of the root signature at creation. The toggle selects between them in HLSL; editing the old local description later would not modify the created sampler.
  - Data layout: C++ stores the flag as `std::uint32_t`, matching HLSL `uint`, plus three padding integers to complete a 16-byte row. Static assertions check byte offset 96 and total size 112; the aligned draw stride remains 256 bytes. The C++ function parameter may be `bool`, but the uploaded representation is explicitly 32-bit.
  - Unity comparison: this is Repeat versus Clamp texture wrap behavior. DirectX exposes the texture resource and sampler separately, so the same texture can be sampled using either behavior in the same frame.
  - Demo cases: `M` with 3x2 UVs proves repeated checks versus extended edges; `T` to 1x1 makes their interiors look alike because those UVs lie inside the texture range. Exact 0/1 boundaries may differ under WRAP versus CLAMP. The cube remains a 1x1 WRAP reference. For a negative-coordinate experiment, set the pyramid's U offset to -0.5 and compare `M`: WRAP repeats the other side, CLAMP extends the left edge.
  - Reading targets: [D3D12 texture address modes](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_texture_address_mode), [root signature static sampler examples](https://learn.microsoft.com/en-us/windows/win32/direct3d12/example-root-signatures), HLSL `SamplerState` and `Texture2D.Sample`.
  - Build status: `cmake --build --preset debug-directx --target directx_sandbox` passes. Both embedded shaders compile with FXC `/WX` (`vs_5_0` and `ps_5_0`). `git diff --check` passes.
  - Runtime status: visual output and the `M`/`T` comparison have not been verified in a running window during this block.
  - Completed verification 1/3: the learner identified WRAP lookup `(0.25, 0.4)` and CLAMP lookup `(1, 0.4)` for incoming UV `(1.25, 0.4)` (the WRAP answer had a minor decimal typo clarified in chat).
  - Completed verification 2/3: after correcting a WRAP/CLAMP mix-up, the learner correctly mapped `(2.3, 0.6)` to CLAMP `(1, 0.6)` and WRAP `(0.3, 0.6)`, and explained why interior 1x1 UVs look the same under both modes.
  - Completed verification 3/3: the learner identified the two static samplers and the `use_clamp_sampler` branch selecting the sample operation. Clarification: pressing M toggles the CPU selection copied into the pyramid's draw constants; both static samplers remain available.
  - Verification status: 3/3 passed.

Active graphics API block:

- 18.3/18.3 Texture filtering
  - Added functionality: the root signature includes four static samplers: point WRAP (`s0`), point CLAMP (`s1`), linear WRAP (`s2`), and linear CLAMP (`s3`). The new per-draw `use_linear_filter` flag selects the filter independently of `use_clamp_sampler`.
  - Visible result: the pyramid starts with bilinear filtering and the cube remains a point-filtered reference. Press `F` to compare smooth checker transitions with hard texel boundaries on the same pyramid. Both begin at 1x1 UV scale with WRAP addressing. Move closer with `W` (and strafe with `A/D` if needed) to magnify the texture; `R` resets the camera. `M` and `T` still control the pyramid's addressing and UV scale.
  - Crucial code: `create_textured_lit_mesh_pipeline()` creates both filter choices for each address mode; `update_camera_from_input()` toggles the CPU flag on each F key press; `update_draw_constants()` passes the choice for the pyramid and false for the cube; `make_draw_constants()` stores it in the current frame's uploaded data; `pixel_main()` selects one of four `Sample` calls.
  - Crucial snippets:

```cpp
samplers[2].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
samplers[3].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
```

```hlsl
// Within the linear-filter branch, addressing is still selected separately.
if (use_clamp_sampler != 0)
    sampled_color = checker_texture.Sample(linear_clamp_sampler, input.uv);
else
    sampled_color = checker_texture.Sample(linear_wrap_sampler, input.uv);
```

  - Explanation: a texel is one stored texture pixel. Point filtering chooses one nearest texel. Bilinear filtering blends the surrounding 2x2 texels using weights determined by the sample's position between their centers. At a texel center, that texel has full weight; halfway between two centers in one row, each contributes half. In the middle of four centers, each contributes one quarter. The original texture pixels are not modified.
  - Separate controls: UV scale/offset sets the sample coordinates; address mode resolves out-of-range texel lookups; filtering determines how sampled texel colors combine. `F` changes only the filter choice. Bilinear filtering also uses the chosen address mode when its neighboring taps cross a texture boundary.
  - API naming: MIN applies when the texture is reduced on screen, MAG when enlarged, and MIP controls sampling between mip levels. This block uses linear MIN/MAG with point MIP. The checker texture and SRV expose only one mip level, so there is no mip-level blending. Bilinear filtering can soften transitions but cannot solve severe minification aliasing without suitable mipmaps.
  - Data layout: `use_linear_filter` is a 32-bit integer at byte 100 in both C++ and HLSL. It replaces one padding word; two padding words remain. `DrawConstants` stays 112 bytes and each draw's buffer stride stays 256 bytes. Static assertions check the layout.
  - Unity comparison: this is the familiar Point versus Bilinear filter choice. Here it is stored in separate DirectX samplers, and frame-local draw constants select one explicitly.
  - Demo cases: move near the pyramid and toggle F to see hard versus blended checker boundaries; constant-color checker interiors look the same because all neighboring texels have the same color; toggle M to verify filtering and addressing can be combined independently; move far away or enable 3x2 scale with T to observe that bilinear alone does not guarantee shimmer-free minification. Keep the same scale and address mode while comparing F.
  - Reading targets: [bilinear filtering and texel weights](https://learn.microsoft.com/en-us/windows/uwp/graphics-concepts/bilinear-texture-filtering), [D3D12 filter modes](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_filter), magnification, minification, mipmaps (follow-up topic).
  - Build status: `cmake --build --preset debug-directx --target directx_sandbox` passes. Both embedded shaders compile with FXC `/WX` (`vs_5_0` and `ps_5_0`). `git diff --check` passes.
  - Runtime status: visual output and F/M/T interaction have not been verified in a running window during this block.
  - Completed verification 1/3: the learner explained that point filtering picks a texel while bilinear blends neighboring texels, smoothing transitions; clarification specified one nearest texel versus four weighted neighbors.
  - Completed verification 2/3: the learner correctly predicted no difference when all four neighboring texels have the same color, since blending identical colors preserves that color.
  - Completed verification 3/3: the learner distinguished unchanged texture data from sampler filtering/addressing rules, explaining that changing how texels are sampled does not require replacing the texture. UV sample positions remain unchanged when toggling the filter.
  - Verification status: 3/3 passed. Chapter 18 complete. No active question; await the learner's request before preparing the next block.

Archived previous C++ gated substep:

This archive is retained for context only; it no longer gates the active CPU renderer track.

- 15.5/15.5 Deliberately finding bugs like use-after-free.
- Old rule at the time: do not mark chapter 15 complete until the learner answers the verification question for 15.5 successfully.

Archived previous C++ lesson handoff:

Lesson name:

15.5/15.5 Deliberately finding bugs like use-after-free.

Ideas/research targets:

- Deliberately reproducing memory bugs.
- Use-after-free.
- Dangling pointers and non-owning observers.
- Object lifetime vs pointer value lifetime.
- `std::unique_ptr` ownership.
- Stack object lifetime.
- Bounds checks before indexing.
- AddressSanitizer reports.
- Keeping unsafe practice snippets commented out by default.
- Debugger and sanitizer workflow together.

Important logical blocks:

```cpp
struct DebugSample
{
    int frame_id;
    int shaded_pixel_count;
};
```

```cpp
void run_safe_stack_reference_demo()
{
    DebugSample stack_sample{42, 4096};
    const DebugSample* observer = &stack_sample;

    print_debug_sample("valid stack object through observer", *observer);

    std::cout << "the observer is valid only while stack_sample is still alive\n";
}
```

```cpp
void run_safe_owner_demo()
{
    const auto owned_sample = std::make_unique<DebugSample>(DebugSample{43, 8192});
    const DebugSample* observer = owned_sample.get();

    print_debug_sample("valid heap object through unique_ptr owner", *observer);

    std::cout << "when owned_sample is destroyed, observer must not be used\n";
}
```

```cpp
// DebugSample* raw_sample = new DebugSample{46, 16384};
// delete raw_sample;
// print_debug_sample("use-after-free sample", *raw_sample);
//
// The pointer value still exists after delete, but the DebugSample object is gone.
// Dereferencing raw_sample after delete is undefined behavior.
```

```cpp
// const DebugSample* escaped_observer = nullptr;
// {
//     const auto owner = std::make_unique<DebugSample>(DebugSample{47, 32768});
//     escaped_observer = owner.get();
// }
// print_debug_sample("dangling observer", *escaped_observer);
//
// escaped_observer points at storage whose owner has already destroyed the object.
```

```cpp
const std::vector<DebugSample> samples{
    DebugSample{44, 1024},
    DebugSample{45, 2048},
};

const std::size_t selected_index = 1;

if (selected_index < samples.size())
{
    print_debug_sample("bounds-checked vector lookup", samples[selected_index]);
}
```

A deliberate bug is useful when it is isolated, reproducible, and easy to turn off again. The active demo keeps unsafe snippets commented out by default so the normal executable remains safe, while still giving a concrete block to uncomment under the `debug-asan` preset.

The key distinction is object lifetime versus handle value lifetime. A pointer is just an address-like handle. After `delete raw_sample;`, the pointer variable still contains a value, but the object it used to point at has ended its lifetime. Dereferencing it is use-after-free and has undefined behavior.

A non-owning pointer from `unique_ptr::get()` has the same rule: it does not keep the object alive. It is valid only while the owning `std::unique_ptr` still owns a live object. If that observer escapes the owner's lifetime, it becomes dangling.

Bounds bugs are the same kind of discipline applied to containers. A vector owns a range of elements. An index is valid only if it names an element inside that range. Checking `selected_index < samples.size()` before indexing keeps the access inside the vector's lifetime and bounds.

The active demo has four cases:

- Stack object plus observer pointer: safe while the stack object is still alive.
- `std::unique_ptr` owner plus observer pointer: safe while the owner still owns the object.
- Bounds-checked vector lookup: safe because the index is checked before access.
- Commented use-after-free and escaped-observer snippets: unsafe practice cases for AddressSanitizer.

AddressSanitizer workflow for the unsafe practice case:

1. Select the `rendering_sandbox` run configuration.
2. Select or configure the `debug-asan` preset.
3. Temporarily uncomment exactly one unsafe block in `show_deliberate_bug_notes()`.
4. Build and run.
5. Read the sanitizer report: look for the invalid access type, the allocation stack, the free/destruction stack, and the bad read stack.
6. Re-comment the unsafe block after the report is understood.

This differs from typical C# because C# references normally point to managed objects whose lifetime is controlled by the garbage collector. C++ pointers and references do not automatically keep objects alive. The program must make ownership and lifetime boundaries explicit, and tools like AddressSanitizer help catch cases where that reasoning is wrong at runtime.

Debug build/runtime pass after adding the 15.5 demo. `debug-asan` build/runtime also passes when launched from a Visual Studio developer environment so the ASan runtime is on `PATH`.

Current question for 15.5/15.5:

1. After `delete raw_sample;`, why is `raw_sample` still a pointer value but no longer safe to dereference, and what should AddressSanitizer help you identify in that case?

Previous passed lesson:

15.3/15.5 sanitizers is passed.

Passing answer notes:

- Sanitizers can catch runtime memory bugs such as out-of-bounds access and use-after-free.
- A compiler warning might not prove those bugs statically because they can depend on executed runtime paths.
- In the raw pointer example, the pointer variable still exists after `delete raw;`, but the pointed-to `Sample` object has been freed.
- Reading `raw->value` after `delete` uses a dangling pointer, so AddressSanitizer can report it as use-after-free.

Earlier skipped/unverified lesson:

15.4/15.5 profiler was force-skipped at the learner's request (`go next chapter`).

Skipped question:

```text
Why should you use a profiler before optimizing, and why can a small function like `average_3x3` still be the real hot path?
```

Previous skipped/unverified lesson:

15.2/15.5 compiler warnings was force-skipped at the learner's request (`go 15 3`).

Skipped question:

```text
Why is it better to fix the cause of a compiler warning, such as an ignored [[nodiscard]] result or a signed/unsigned loop comparison, instead of just suppressing the warning?
```

Previous 15.2/15.5 handoff:

15.2/15.5 compiler warnings was skipped/unverified.

Ideas/research targets:

- Compiler warning.
- Warning level.
- Treating warnings as defects to inspect.
- `[[nodiscard]]`.
- Signed/unsigned mismatch.
- `std::size_t`.
- Intentional casts.
- Fixing the cause instead of silencing the warning.

Important logical blocks:

```cpp
struct DebugPixel
{
    int x;
    int y;
    int red;
    int green;
    int blue;
};
```

```cpp
[[nodiscard]] bool is_valid_channel(int value)
{
    return value >= 0 && value <= 255;
}
```

```cpp
// Bad pattern: this ignores a result explicitly marked [[nodiscard]].
// is_valid_channel(clamped_pixel.red);

// Bad pattern: std::vector::size() returns std::size_t, not int.
// for (int index = 0; index < channels.size(); ++index)
// {
//     std::cout << channels[index] << '\n';
// }
```

Previous 14.2/14.3 handoff:

14.2/14.3 synchronization and shared data is passed.

Research targets:

- `std::thread`
- worker thread vs main thread
- thread function
- `join()`
- `joinable()`
- `detach()`
- `std::terminate`
- thread lifetime and handle ownership

Important logical blocks:

```cpp
struct TileWork
{
    int tile_id;
    int pixel_count;
};
```

```cpp
void process_tile(TileWork work)
{
    int shaded_pixels = 0;

    for (int pixel = 0; pixel < work.pixel_count; ++pixel)
    {
        shaded_pixels += 1;
    }

    std::cout << "worker " << work.tile_id
              << " shaded " << shaded_pixels << " pixels\n";
}
```

```cpp
std::vector<std::thread> workers;

for (TileWork tile : tiles)
{
    workers.emplace_back(process_tile, tile);
}
```

```cpp
for (std::thread& worker : workers)
{
    worker.join();
}
```

`std::thread` starts a separate thread of execution. In the demo, each worker thread runs `process_tile` with its own copied `TileWork` value. The main thread continues after starting each worker, so worker output can appear in an order that is not the same as the start order.

`join()` waits for a thread to finish. Joining is required here because the program must not leave the demo while the worker threads are still running. A joinable `std::thread` object must be joined or detached before it is destroyed; otherwise the program calls `std::terminate`.

This first concurrency substep avoids shared mutable data on purpose. Each worker owns its `TileWork` copy and only computes a local `shaded_pixels` value. Synchronization for shared data comes in the next substep.

This differs from C# `Task`/`Thread` code because C++ exposes the lifetime rule directly through the `std::thread` object. The thread object is not just a managed handle that can be forgotten safely; if it is still joinable at destruction, that is a program error.

Build and runtime pass after adding the demo.

Question for 14.1/14.3:

1. What does `join()` do for a `std::thread`, and why would destroying a still-joinable `std::thread` object be a serious lifetime/control-flow error?

Previous passed lesson:

13.5/13.5 passing by value vs reference in hot paths is passed.

Passing answer notes:

- Passing a larger object such as `RenderItem` by value creates a copied parameter object for each call.
- Passing by `const RenderItem&` borrows the existing object without copying it and prevents mutation through that reference.
- Small cheap value types, such as `int`, `float`, pointers, or `Vector3`-style small structs, can reasonably be passed by value.
- Passing by value is also reasonable when the function needs its own independent copy, will store the value, modify it locally, or move from it.

Previous 13.5/13.5 handoff:

Important logical blocks:

```cpp
struct RenderItem
{
    std::array<float, 16> transform;
    std::array<float, 4> tint;
    std::uint32_t material_id;
    std::uint32_t vertex_count;
};
```

```cpp
std::uint32_t count_vertices_by_value(RenderItem item)
{
    return item.vertex_count;
}

std::uint32_t count_vertices_by_reference(const RenderItem& item)
{
    return item.vertex_count;
}
```

```cpp
for (const RenderItem& item : items)
{
    total += count_vertices_by_value(item);
}
```

```cpp
for (const RenderItem& item : items)
{
    total += count_vertices_by_reference(item);
}
```

Passing by value gives the function its own parameter object. For a larger type such as `RenderItem`, that means each call must create a copied `RenderItem` parameter, even if the function only reads `vertex_count`.

Passing by `const RenderItem&` borrows the original object without copying it and promises not to mutate it through that reference. In hot loops over many larger objects, avoiding repeated copies can matter.

This does not mean references are always better. Small cheap types such as `int`, `float`, pointers, and small trivially copyable structs are often better passed by value. Passing by value is also the right choice when the function needs its own independent copy or intends to take/move ownership.

This differs from typical C# because C# class variables are references by default, while ordinary C++ class and struct objects are values by default. Passing a C++ object by value copies the object unless optimized or moved; passing by reference is the explicit way to borrow an existing object.

Build and runtime pass after adding the demo.

Question for 13.5/13.5:

1. In a hot loop over `std::vector<RenderItem>`, why can `count_vertices_by_value(RenderItem item)` be more expensive than `count_vertices_by_reference(const RenderItem& item)`, and when would passing by value still be a reasonable choice?

Previous passed lesson:

13.4/13.5 structs/classes and data layout is passed.

Passing answer notes:

- Different member types have different sizes and alignment requirements.
- The compiler keeps members in declaration order but may insert padding so each member starts at a suitably aligned address.
- Reordering members can reduce padding, changing `sizeof(T)` even when the logical fields are the same.
- In `std::vector<T>`, the stride from one element to the next is `sizeof(T)`, so a larger padded type means more bytes touched while iterating and fewer objects fitting into cache-sized chunks.

Previous 13.4/13.5 handoff:

Important logical blocks:

```cpp
struct Vertex2D
{
    float x;
    float y;
    std::uint32_t color;
};

class ClassVertex2D
{
public:
    float x;
    float y;
    std::uint32_t color;
};
```

```cpp
struct PoorlyOrderedSample
{
    bool visible;
    double depth;
    std::uint16_t material_id;
};

struct CompactSample
{
    double depth;
    std::uint16_t material_id;
    bool visible;
};
```

```cpp
std::cout << "sizeof " << sizeof(PoorlyOrderedSample) << '\n';
std::cout << "visible offset: " << offsetof(PoorlyOrderedSample, visible) << '\n';
std::cout << "depth offset: " << offsetof(PoorlyOrderedSample, depth) << '\n';
std::cout << "material_id offset: " << offsetof(PoorlyOrderedSample, material_id) << '\n';
```

An ordinary C++ `struct` or `class` object stores its non-static data members inside the object. `struct` and `class` mainly differ in default access: `struct` defaults to public, `class` defaults to private. The member storage rules are not fundamentally different just because the keyword changed.

Members are laid out in declaration order, but the compiler may insert padding between members and at the end of the object so each member and each array/vector element satisfies alignment requirements. That padding is part of `sizeof(T)`.

Member order can change total object size. A small member before a highly aligned member, such as a `bool` before a `double`, may force padding before the `double`. Grouping more aligned/larger members first can reduce padding in simple standard-layout types.

When these objects are stored in `std::vector<T>`, the distance from one element to the next is `sizeof(T)`. A smaller `sizeof(T)` can mean denser memory, fewer bytes touched in hot loops, and better cache behavior.

This differs from typical C# because C# classes are reference types by default and their object layout is normally managed by the runtime. In C++, ordinary class and struct objects have value semantics by default, and their member order directly affects object size and array/vector stride.

Build and runtime pass after adding the demo.

Question for 13.4/13.5:

1. Why can changing the declaration order of members change `sizeof(T)`, and why does that matter when many `T` objects are stored in a `std::vector<T>`?

Previous passed lesson:

13.3/13.5 cache-friendly loops is passed.

Passing answer notes:

- `std::vector<Vertex2D>` stores the actual `Vertex2D` objects contiguously, so the loop reads nearby vertex data directly.
- `std::vector<std::unique_ptr<Vertex2D>>` stores pointer objects contiguously, but each pointer can lead to a separately allocated `Vertex2D`.
- The indirect loop reads a pointer slot first, then follows that pointer to the actual object, which can create extra memory jumps.

Previous 13.3/13.5 handoff:

Important logical blocks:

```cpp
std::uint32_t sum_blue_contiguous(const std::vector<Vertex2D>& vertices)
{
    std::uint32_t total = 0;

    for (const Vertex2D& vertex : vertices)
    {
        total += blue_channel(vertex);
    }

    return total;
}
```

```cpp
std::uint32_t sum_blue_indirect(const std::vector<std::unique_ptr<Vertex2D>>& vertices)
{
    std::uint32_t total = 0;

    for (const std::unique_ptr<Vertex2D>& vertex : vertices)
    {
        total += blue_channel(*vertex);
    }

    return total;
}
```

```cpp
const std::vector<Vertex2D> contiguous_vertices{
    Vertex2D{0.0F, 0.5F, 0x00000020},
    Vertex2D{-0.5F, -0.5F, 0x00000040},
    Vertex2D{0.5F, -0.5F, 0x00000060},
    Vertex2D{0.0F, -0.75F, 0x00000080},
};

std::vector<std::unique_ptr<Vertex2D>> indirect_vertices;
```

A cache-friendly loop usually walks predictable nearby memory. The `std::vector<Vertex2D>` loop reads `Vertex2D` objects directly from one contiguous block, so after reading one element the next element is nearby and predictable.

The indirect version stores owning pointers contiguously, but the actual `Vertex2D` objects are separate allocations. Each iteration first reads a pointer from the vector, then follows that pointer to another address to read the vertex. That extra indirection can make the access pattern less predictable and less cache-friendly.

This does not mean pointers are always bad. Pointers are useful for ownership, optional objects, polymorphism, and stable identity. The performance point is narrower: if hot code just needs to process many same-shaped objects, storing the objects contiguously and looping forward is often the better default.

This differs from typical C# because C# code often hides whether a collection contains inline values or references to separately allocated objects. In C++, `std::vector<Vertex2D>` versus `std::vector<std::unique_ptr<Vertex2D>>` makes the storage and indirection choice explicit.

Build and runtime pass after adding the demo.

Question for 13.3/13.5:

1. Why is the loop over `std::vector<Vertex2D>` usually more cache-friendly than the loop over `std::vector<std::unique_ptr<Vertex2D>>`, even though both vectors store their own elements contiguously?

Previous passed lesson:

13.2/13.5 allocations and capacity is passed.

Passing answer notes:

- `size()` is the number of live elements currently in the vector.
- `capacity()` is the number of elements the vector can currently hold in its allocated storage before it must reallocate.
- Reallocation moves or copies existing elements into a new contiguous memory block.
- Pointers, references, and iterators to elements in the old block are invalidated after reallocation.

Previous 13.2/13.5 handoff:

Important logical blocks:

```cpp
std::vector<Vertex2D> dynamic_vertices;

dynamic_vertices.push_back(Vertex2D{0.0F, 0.5F, 0xff0000ff});
dynamic_vertices.push_back(Vertex2D{-0.5F, -0.5F, 0x00ff00ff});
dynamic_vertices.push_back(Vertex2D{0.5F, -0.5F, 0x0000ffff});
```

```cpp
std::cout << "size " << dynamic_vertices.size()
          << ", capacity " << dynamic_vertices.capacity()
          << ", data " << static_cast<const void*>(dynamic_vertices.data()) << '\n';
```

```cpp
std::vector<Vertex2D> reserved_vertices;
reserved_vertices.reserve(4);

reserved_vertices.push_back(Vertex2D{0.0F, 0.5F, 0xff0000ff});
reserved_vertices.push_back(Vertex2D{-0.5F, -0.5F, 0x00ff00ff});
reserved_vertices.push_back(Vertex2D{0.5F, -0.5F, 0x0000ffff});
reserved_vertices.push_back(Vertex2D{0.0F, -0.75F, 0xffffffff});
```

`size()` is the number of live elements in the vector. `capacity()` is the number of element slots currently allocated in the vector's storage block. A vector can have capacity greater than size; those extra slots are raw available storage, not live `T` objects yet.

When `push_back` happens and `size() < capacity()`, the vector can construct the new element in the existing storage block. When `push_back` would exceed capacity, the vector must allocate a larger block, move or copy the existing elements into it, destroy the old elements in the old block, and release the old block.

That reallocation changes `data()`. Any pointers, references, or iterators to elements in the old vector storage become invalid after such a reallocation. Reserving enough capacity up front can avoid repeated reallocations while filling a vector.

This differs from typical C# `List<T>` usage mostly in visibility and consequences. C# lists also have count and capacity internally, but C++ exposes raw addresses and lets you hold pointers/references/iterators to elements. That means reallocation invalidation is something C++ code must actively respect.

Build and runtime pass after adding the demo.

Question for 13.2/13.5:

1. What is the difference between `size()` and `capacity()` in a `std::vector`, and why do pointers or references to vector elements become unsafe after a `push_back` that forces reallocation?

Previous passed lesson:

13.1/13.5 contiguous storage in vectors is passed.

Passing answer notes:

- `std::vector<Vertex2D>` stores live `Vertex2D` elements in one contiguous block.
- Element addresses advance by `sizeof(Vertex2D)`.
- Padding can exist inside each `Vertex2D` and is included in `sizeof(Vertex2D)`, but the vector does not add separate gaps between elements.
- Pointer arithmetic on `Vertex2D*` advances in units of `Vertex2D`, so `triangle.data() + 1` points to element 1, not one byte after element 0.

Previous 13.1/13.5 handoff:

Important logical blocks:

```cpp
struct Vertex2D
{
    float x;
    float y;
    std::uint32_t color;
};
```

```cpp
std::vector<Vertex2D> triangle;
triangle.reserve(3);

triangle.push_back(Vertex2D{0.0F, 0.5F, 0xff0000ff});
triangle.push_back(Vertex2D{-0.5F, -0.5F, 0x00ff00ff});
triangle.push_back(Vertex2D{0.5F, -0.5F, 0x0000ffff});
```

```cpp
const Vertex2D* first = triangle.data();
const Vertex2D* second = first + 1;

// data() points at element 0.
// data() + 1 points at element 1.
```

`std::vector<T>` stores its live elements contiguously: element 0, then element 1, then element 2, with each element occupying `sizeof(T)` bytes. `triangle.data()` returns a pointer to the first element in that contiguous block. Pointer arithmetic works in units of `T`, so `triangle.data() + 1` points to the next `Vertex2D`, not one raw byte later.

This matters for performance because contiguous data is predictable for the CPU. A loop over `std::vector<Vertex2D>` walks forward through memory. That is usually friendlier to caches than following pointers to objects scattered across the heap.

This differs from typical C# usage because many C# collections store references to managed objects, and those objects may be separate allocations. C++ `std::vector<Vertex2D>` stores the `Vertex2D` objects themselves inline in the vector's contiguous storage. The C# comparison is closer to an array of value-type structs than to a `List<SomeClass>` containing object references.

Build and runtime pass after adding the demo.

Question for 13.1/13.5:

1. In the `std::vector<Vertex2D>` demo, what does it mean that the elements are contiguous, and why does `triangle.data() + 1` point to element 1 rather than one byte after element 0?

Previous passed lesson:

12.4/12.4 non-type template parameters and fixed-size data is passed.

Passing answer notes:

- `FixedSampleBuffer<int, 3>` and `FixedSampleBuffer<int, 5>` are different concrete types because `Capacity` is part of the template argument list.
- `std::array<T, Capacity>` needs `Capacity` at compile time because the size is part of the type.
- A normal runtime variable cannot be used as a non-type template argument.
- A compile-time constant such as `constexpr std::size_t size = 3;` can be used as the non-type template argument.

Previous 12.4/12.4 handoff:

Important logical blocks:

```cpp
// T is a type template parameter.
// Capacity is a non-type template parameter: a compile-time value.
template <typename T, std::size_t Capacity>
class FixedSampleBuffer
{
public:
    bool add(T value)
    {
        if (size_ == Capacity)
        {
            return false;
        }

        values_[size_] = value;
        ++size_;
        return true;
    }

private:
    std::size_t size_ = 0;
    std::array<T, Capacity> values_{};
};
```

```cpp
FixedSampleBuffer<int, 3> frame_times{"last frame times in milliseconds"};
FixedSampleBuffer<RenderLayer, 2> layers{"visible render layers"};
```

```cpp
// std::array is a standard class template with a non-type parameter too.
std::array<int, 3> rgb{255, 128, 32};
std::array<int, 4> rgba{255, 128, 32, 255};
```

```cpp
// Bad pattern: runtime variables cannot be used as non-type template arguments.
std::size_t runtime_capacity = 3;

// FixedSampleBuffer<int, runtime_capacity> invalid{"runtime-sized buffer"};
```

A template parameter does not have to be a type. `Capacity` is a value parameter whose value must be known at compile time. `FixedSampleBuffer<int, 3>` means the compiler creates a concrete type whose backing storage is `std::array<int, 3>`. `FixedSampleBuffer<int, 5>` would be a different concrete type with a different compile-time capacity.

This matters for fixed-size data because the size is part of the type. `std::array<int, 3>` and `std::array<int, 4>` are different concrete types. The compiler knows their sizes while compiling, so no heap allocation is needed just to decide the array length.

The non-type template argument must be usable as a compile-time constant. A runtime variable such as `runtime_capacity` cannot be used as `FixedSampleBuffer<int, runtime_capacity>` because the compiler must instantiate the type before the program runs.

This differs from C# arrays and `List<T>` sizing. In C#, array length is usually a runtime value and not part of the static type in ordinary code. In C++, `std::array<T, N>` puts `N` into the type itself.

Build and runtime pass after adding the demo.

Question for 12.4/12.4:

1. Why is `FixedSampleBuffer<int, 3>` a different concrete type from `FixedSampleBuffer<int, 5>`, and why can the `3` or `5` be used for `std::array<T, Capacity>` while a normal runtime variable cannot be used as the template argument?

Previous passed lesson:

12.3/12.4 class templates and STL container types is passed.

Passing answer notes:

- `SampleBuffer<T>` is a class-template pattern.
- For `SampleBuffer<int>`, the compiler substitutes `int` for every `T`, so `std::vector<T>` becomes `std::vector<int>`, `add(T)` becomes an `int` parameter, and `latest()` returns `const int&`.
- For `SampleBuffer<RenderLayer>`, the same `T` positions become `RenderLayer`.
- Those instantiations are different concrete types and are not interchangeable.

Previous 12.3/12.4 handoff:

Important logical blocks:

```cpp
// A class template is a pattern for making concrete class types.
// SampleBuffer<int> stores ints.
// SampleBuffer<RenderLayer> stores RenderLayer objects.
template <typename T>
class SampleBuffer
{
public:
    explicit SampleBuffer(const char* label)
        : label_(label)
    {
    }

    void add(T value)
    {
        values_.push_back(value);
    }

    const T& latest() const
    {
        return values_.back();
    }

private:
    const char* label_;
    std::vector<T> values_;
};
```

```cpp
SampleBuffer<int> frame_times{"frame times in milliseconds"};
frame_times.add(16);
frame_times.add(18);

SampleBuffer<RenderLayer> layers{"render layers"};
layers.add(RenderLayer{"background", 0});
layers.add(RenderLayer{"ui", 5});
```

```cpp
// STL containers are class templates too.
std::vector<int> retry_counts{0, 1, 1};
std::vector<RenderLayer> overlay_layers{{"debug", 10}, {"profiler", 11}};
```

A class template is a compile-time pattern for producing concrete class types. `SampleBuffer<int>` and `SampleBuffer<RenderLayer>` are not one runtime class that stores any object. They are different concrete types created from the same template pattern.

Inside `SampleBuffer<T>`, the member `std::vector<T> values_;` means the stored element type changes with the template argument. For `SampleBuffer<int>`, the member is a `std::vector<int>`. For `SampleBuffer<RenderLayer>`, the member is a `std::vector<RenderLayer>`.

This is the same idea behind STL containers. `std::vector<int>` and `std::vector<RenderLayer>` share the same class-template source pattern, but the compiler treats each instantiation as a concrete C++ type with its own element type and type checking.

The C# comparison is approximate: `List<int>` and `List<RenderLayer>` are constructed generic types from `List<T>`. In C++, templates are instantiated at compile time and the generated concrete code must satisfy the operations used for that specific `T`.

Build and runtime pass after adding the demo.

Question for 12.3/12.4:

1. In `SampleBuffer<T>`, why does `std::vector<T> values_;` become `std::vector<int>` for `SampleBuffer<int>` but `std::vector<RenderLayer>` for `SampleBuffer<RenderLayer>`, and why are those two `SampleBuffer` instantiations different concrete types?

Previous passed lesson:

12.2/12.4 template type requirements and compile-time errors is passed.

Passing answer notes:

- `UnprintableSample` has `operator<`, so it can satisfy `clamp_value<T>`.
- `print_clamped_sample<T>` also needs `operator<<` because it streams `value` and `clamped` into `std::cout`.
- The compiler discovers the missing `operator<<` at compile time when it tries to instantiate `print_clamped_sample<UnprintableSample>`.

Previous 12.2/12.4 handoff:

Important logical blocks:

```cpp
// This custom type can be ordered because it supplies operator<.
struct RenderLayer
{
    const char* name;
    int order;
};

bool operator<(RenderLayer left, RenderLayer right)
{
    return left.order < right.order;
}
```

```cpp
// This function template does not say "T must be comparable" explicitly.
// The requirement comes from the body using value < minimum and maximum < value.
template <typename T>
T clamp_value(T value, T minimum, T maximum)
{
    if (value < minimum)
    {
        return minimum;
    }

    if (maximum < value)
    {
        return maximum;
    }

    return value;
}
```

```cpp
// This second template adds another requirement.
// T must work with clamp_value<T>, and T must be printable with operator<<.
template <typename T>
void print_clamped_sample(const char* label, T value, T minimum, T maximum)
{
    const T clamped = clamp_value(value, minimum, maximum);
    std::cout << label << ": input " << value << ", clamped " << clamped << '\n';
}
```

```cpp
// Bad pattern: UnorderedSample has no operator<.
struct UnorderedSample
{
    int value;
};

// clamp_value(UnorderedSample{2}, UnorderedSample{0}, UnorderedSample{5});
// This fails because clamp_value<T> needs less-than comparisons.
```

```cpp
// Bad pattern: this type can be ordered, but cannot be printed.
struct UnprintableSample
{
    int value;
};

bool operator<(UnprintableSample left, UnprintableSample right)
{
    return left.value < right.value;
}

// print_clamped_sample("sample", UnprintableSample{2}, UnprintableSample{0}, UnprintableSample{5});
// This fails because print_clamped_sample<T> also needs operator<<.
```

C++ template requirements come from the operations the template body uses. `clamp_value<T>` requires less-than comparison because its body uses `<`. `print_clamped_sample<T>` has a larger set of requirements because it calls `clamp_value<T>` and also streams values into `std::cout`.

Those requirements are checked when the compiler forms a concrete instantiation. A type can satisfy one template and fail another. `UnprintableSample` can satisfy the comparison part, but it still cannot instantiate `print_clamped_sample<T>` because there is no `operator<<` for printing it.

This is different from typical C# generics because the requirements are not necessarily listed in a `where T : ...` clause. In basic unconstrained C++ templates, the body itself creates the requirements. Concepts can make requirements explicit later, but the underlying issue is still compile-time: the concrete instantiated code must be valid C++.

Build and runtime pass after adding the demo.

Question for 12.2/12.4:

1. Why can `UnprintableSample` satisfy `clamp_value<T>` but still fail with `print_clamped_sample<T>`, and at what point does the compiler discover that failure?

Previous passed lesson:

12.1/12.4 function templates and concrete instantiations is passed.

Passing answer notes:

- A function template is a compile-time pattern used to instantiate concrete functions for the types used at call sites.
- Calling the same template with `int` and `float` works because the compiler can form valid concrete versions for those types.
- The template body still imposes requirements on `T`; for `clamp_value<T>`, `T` must support less-than comparisons.
- A custom type without a matching `operator<` fails when the compiler tries to instantiate the template body for that type.

Previous 12.1/12.4 handoff:

Important logical blocks:

```cpp
// T is a template parameter: the compiler substitutes a concrete type
// when code calls this function template.
template <typename T>
T clamp_value(T value, T minimum, T maximum)
{
    if (value < minimum)
    {
        return minimum;
    }

    if (maximum < value)
    {
        return maximum;
    }

    return value;
}
```

```cpp
// These calls instantiate concrete functions from the same template pattern.
const int screen_x = clamp_value(840, 0, 799);
const float brightness = clamp_value(1.35F, 0.0F, 1.0F);

// Conceptually, the compiler needs clamp_value<int> and clamp_value<float>.
```

```cpp
// Bad pattern: this type has no less-than comparison.
struct UnorderedSample {};

// clamp_value(UnorderedSample{}, UnorderedSample{}, UnorderedSample{});
// This would fail when instantiated because the template body uses operator<.
```

A function template is a compile-time source pattern for making concrete functions. Calling `clamp_value` with `int` arguments makes the compiler instantiate an `int` version. Calling it with `float` arguments makes the compiler instantiate a `float` version. The template is not one dynamically typed runtime function; each concrete instantiation still has to compile as normal C++.

The body of `clamp_value<T>` uses `<`, so the chosen `T` must support the comparisons in that body. Built-in numeric types work. A type with no less-than operation fails at compile time when the compiler tries to instantiate the template for that type.

This is different from typical C# generics. C# generic methods are checked using declared constraints such as `where T : ...`. An unconstrained C++ template is checked against the operations its body actually uses when a concrete instantiation is formed. Later C++ features such as concepts can make those requirements explicit, but this first substep focuses on the basic template-instantiation model.

Build and runtime pass after adding the demo.

Question for 12.1/12.4:

1. Why can the same `clamp_value<T>` template be called with both `int` and `float`, and what exactly would make the commented-out `UnorderedSample` call fail at compile time?

Previous passed lesson:

11.3/11.3 lifetime problems with captured references is passed.

Passing answer notes:

- Capturing by reference does not extend the lifetime of the referenced local variable.
- Returning a lambda that captured a local variable by reference can leave the lambda referring to an object that has already been destroyed.
- Calling such a lambda would use a dangling reference and cause undefined behavior.
- Capture by value is the safer choice when the lambda may outlive the local scope.

Previous 11.3/11.3 handoff:

Important logical blocks:

```cpp
// Reference capture is safe while the referenced variable is still alive.
int passing_count = 0;

print_scores_matching(scores, [&passing_count](int score) {
    if (score >= 60)
    {
        ++passing_count;
        return true;
    }

    return false;
});
```

```cpp
// Value capture is safe to return because the lambda owns its copy.
std::function<int()> make_safe_value_counter()
{
    int counter = 0;

    return [counter]() mutable {
        ++counter;
        return counter;
    };
}
```

```cpp
// Bad pattern: do not return a lambda that captured a local variable by reference.
std::function<int()> make_dangling_reference_counter()
{
    int counter = 0;

    return [&counter]() {
        return ++counter;
    };
}

// The returned lambda refers to counter after counter has been destroyed.
```

Reference capture does not extend the referenced variable's lifetime. If the lambda outlives the local variable it captured by reference, the lambda has a dangling reference. Capture by value is the safer choice when the lambda may be stored, returned, or run after the local scope ends.

This differs from typical C# closure behavior because C++ reference capture is a direct lifetime-sensitive alias to an existing local object. C++ will not keep that local object alive just because a lambda captured it by reference.

Build and runtime pass after adding the demo.

Question for 11.3/11.3:

1. Why is it unsafe to return a lambda that captured a local variable by reference, like `[&counter]`, from the function where that local variable was created?

Previous passed lesson:

11.2/11.3 captures by value and by reference is passed.

Passing answer notes:

- `[threshold]` captures a copy of the value that existed when the lambda was created, so later changing the original `threshold` does not change the lambda's stored value.
- `[&passing_count]` captures a reference to the original variable, so changing it inside the lambda changes the same outside variable.

Previous 11.2/11.3 handoff:

Important logical blocks:

```cpp
// Capture by value.
// [threshold] copies the current value of threshold into the lambda object.
int threshold = 80;

auto high_score = [threshold](int score) {
    return score >= threshold;
};

threshold = 100;

// Still uses the copied value 80, not the later value 100.
print_scores_matching(scores, high_score);
```

```cpp
// Capture by reference.
// [&passing_count] stores access to the original passing_count variable.
int passing_count = 0;

print_scores_matching(scores, [&passing_count](int score) {
    if (score >= 60)
    {
        ++passing_count;
        return true;
    }

    return false;
});
```

`[name]` captures by value: the lambda gets its own stored copy of the outside local variable's value at the point where the lambda is created. Later changes to the original variable do not change that captured copy.

`[&name]` captures by reference: the lambda uses the original outside local variable. Changes through the lambda affect that original variable, and later changes to the original variable are visible to the lambda.

This is more explicit than typical C# capture behavior. In C++, the capture list makes you choose whether a local variable is copied into the callable object or referenced from it.

Build and runtime pass after adding the demo.

Question for 11.2/11.3:

1. In the demo, why does `[threshold]` keep using `80` after `threshold = 100`, while `[&passing_count]` can update the original `passing_count` variable?

Previous passed lesson:

11.1/11.3 lambda basics is passed.

Passing answer notes:

- In `[](int score) { return score >= 80; }`, `[]` is the capture list and means no outside local variables are captured.
- `(int score)` is the lambda parameter list.
- `{ return score >= 80; }` is the lambda body; the return statement returns whether the score is at least 80.

Previous 11.1/11.3 handoff:

Important logical blocks:

```cpp
// A named function can be passed as behavior.
// The function is declared somewhere else and then referenced by name.
bool is_passing_score(int score)
{
    return score >= 60;
}

print_scores_matching(scores, is_passing_score);
```

```cpp
// A lambda writes the behavior inline at the call site.
// [] means this lambda captures no outside local variables.
// (int score) is the lambda's parameter list.
print_scores_matching(scores, [](int score) {
    return score >= 80;
});
```

```cpp
// General no-capture lambda shape:
// []       capture list
// (...)    parameter list
// { ... }  function body
[](int value) {
    return value > 0;
};
```

A lambda creates a small callable object at the place where it is written. For 11.1/11.3, the important case is a lambda with an empty capture list `[]`: it behaves like inline function-like behavior and does not borrow or copy outside local variables.

This is close to a C# lambda such as `score => score >= 80`, but C++ exposes more syntax because captures, parameter types, object lifetime, and callable object type matter.

Build and runtime pass after adding the demo.

Question for 11.1/11.3:

1. In `[](int score) { return score >= 80; }`, what do the `[]`, `(int score)`, and `{ return score >= 80; }` parts mean?

Previous passed lesson:

10.1/10.1 CMake target basics for this project is passed.

Passing answer notes:

- `add_executable(rendering_sandbox ...)` creates an executable CMake target named `rendering_sandbox`.
- The listed `.cpp` files are source files that belong to that target.
- CMake generates build rules that compile those `.cpp` files into object files and link them into the executable.

Previous 10.1/10.1 handoff:

Important logical blocks:

```cmake
# CMake code is not C++ code.
# These commands live in CMakeLists.txt and are run by CMake before the C++ compiler builds the program.
cmake_minimum_required(VERSION 3.25)

project(CppRenderingJourney
    LANGUAGES CXX
)
```

```text
CMake target:
    A named build item that CMake knows how to produce.

In this project:
    rendering_sandbox is an executable target.

That means:
    CMake will generate build rules that compile the listed .cpp files
    and link their object files into rendering_sandbox.exe.
```

```cmake
# CMakeLists.txt
# add_executable is a CMake command, not a C++ function.
# It creates the executable target named rendering_sandbox.
# The listed .cpp files become sources for that target.
add_executable(rendering_sandbox
    src/main.cpp
    src/cmake_demo.cpp
    src/headers_compilation_demo.cpp
)
```

```cmake
# target_compile_features is also a CMake command.
# It modifies the existing rendering_sandbox target.
# This asks CMake to build that target as C++20.
# It is target-specific: the requirement belongs to rendering_sandbox.
target_compile_features(rendering_sandbox PRIVATE cxx_std_20)
```

```cmake
# set_target_properties is a CMake command.
# It changes properties on the existing rendering_sandbox target.
# This turns off compiler-specific C++ language extensions for that target.
set_target_properties(rendering_sandbox PROPERTIES
    CXX_EXTENSIONS OFF
)
```

```cmake
# target_compile_options is a CMake command.
# It attaches compiler flags to the existing rendering_sandbox target.
# MSVC and non-MSVC compilers use different flag spellings.
target_compile_options(rendering_sandbox PRIVATE
    /W4
    /permissive-
)
```

The target is the central CMake object here. `rendering_sandbox` is not just text and not a C++ object. It is CMake's named build item for this program. `add_executable` creates it. Later CMake commands use the same target name to attach source files, language requirements, properties, and compiler options.

This is different from normal C++ code because none of these commands run inside the program. CMake reads `CMakeLists.txt` during the configure/generate step, then produces build rules for Ninja/MSBuild. After that, the build tool invokes the C++ compiler and linker.

This is different from C# project files because CMake is generating build files for a native C++ toolchain. It must know which target exists, which source files belong to it, and which compile settings apply to it.

Build and runtime pass after adding the demo.

Previous passed lesson:

9.5 include guards and `#pragma once` is passed.

Passing answer notes:

- `#pragma once` prevents repeated inclusion of the same header contents within a given translation unit.
- Repeated definitions, such as class or struct definitions, cause compile errors. Repeated matching declarations are generally allowed, though redundant if repeated manually in one file.
- `#pragma once` applies per translation unit, not once for the whole program.
- A traditional include guard uses a macro check: if the guard macro is not defined, define it and process the header body; later includes in the same translation unit skip the body until `#endif`.
- C++ needs this because `#include` textually inserts header contents. Typical C# `using` statements do not paste source text into the current file.

Previous 9.5 handoff:

Important logical blocks:

```cpp
// translation_unit_helpers.h
// #pragma once tells the compiler/preprocessor:
// include this header's contents only once per translation unit.
#pragma once

const char* helper_translation_unit_name();
int linked_helper_value();
```

```cpp
// headers_compilation_demo.cpp
// The duplicate include is intentional for this lesson.
// #pragma once prevents the declarations from being processed twice here.
#include "translation_unit_helpers.h"
#include "translation_unit_helpers.h"
```

```cpp
// Traditional include guard form.
// This solves the same repeated-include problem without #pragma once.
#ifndef TRANSLATION_UNIT_HELPERS_H
#define TRANSLATION_UNIT_HELPERS_H

const char* helper_translation_unit_name();
int linked_helper_value();

#endif
```

Headers often get included through more than one path. Without include protection, the same header contents can be pasted into one translation unit multiple times. Repeated function declarations are usually allowed but redundant; repeated class, struct, enum, and many variable definitions cause compile errors. `#pragma once` and traditional include guards prevent the repeated contents from being processed again in the same translation unit.

This is different from typical C# because C# does not use textual `#include` to paste file contents into other files. C++ headers are textually included before compilation, so repeated inclusion must be controlled.

Build and runtime pass after adding the demo.

Questions for 9.5:

1. What repeated-include problem does `#pragma once` solve?
2. Why is repeated inclusion more dangerous for a `struct` or `class` definition than for a matching function declaration?
3. Does `#pragma once` mean the header is included once for the whole program, or once per translation unit?
4. What is the traditional include-guard pattern using `#ifndef`, `#define`, and `#endif` doing?
5. Why does C++ need this kind of include protection while typical C# code does not?

Previous passed lesson:

9.4 linking is passed.

Passing answer notes:

- The compiler needs a visible declaration to accept a call such as `linked_helper_value()`.
- The linker later needs a compiled definition/body for that symbol in one of the target's object files.
- If `translation_unit_helpers.cpp` is removed from `CMakeLists.txt` while the header is still included, caller compilation can still succeed, but linking fails because no object file provides the definition.
- Zero compiled definitions produces an unresolved external/missing definition linker error.
- Two normal non-inline compiled definitions produce a multiple definition/duplicate symbol linker error.
- A missing declaration is a compile-time problem because the compiler cannot type-check the call. A missing compiled definition is a link-time problem because the linker cannot resolve the already-compiled call to a function body.

Next lesson to prepare:

- 9.5 Include guards and `#pragma once`.

Previous 9.4 handoff:

Important logical blocks:

```cpp
// translation_unit_helpers.h
// This declaration lets another .cpp compile a call.
// It does not provide the function body.
#pragma once

const char* helper_translation_unit_name();
int linked_helper_value();
```

```cpp
// translation_unit_helpers.cpp
// This definition is compiled into translation_unit_helpers.cpp.obj.
// The linker can use that object file to resolve calls from other object files.
#include "translation_unit_helpers.h"

int linked_helper_value()
{
    return 42;
}
```

```cpp
// headers_compilation_demo.cpp
// This call compiles because the declaration is visible.
// The function body is not in this translation unit.
std::cout << linked_helper_value() << '\n';
```

```cmake
# CMakeLists.txt
# Both .cpp files must be part of the target.
# Otherwise one object file has the call, but no object file provides the body.
add_executable(rendering_sandbox
    src/headers_compilation_demo.cpp
    src/translation_unit_helpers.cpp
)
```

The compiler works one translation unit at a time. It can accept a call when it sees a matching declaration. The linker works after compilation. It takes object files, finds unresolved calls, and connects them to exactly one compiled definition.

If `headers_compilation_demo.cpp` includes the header but `translation_unit_helpers.cpp` is missing from the target, compilation can still succeed for the caller, but linking fails because no compiled object file provides `linked_helper_value()`.

This is different from the usual C# mental model because C# projects usually compile source files together into an assembly. In C++, separate `.cpp` compilation and later linking are visible steps with different failure modes.

Build and runtime pass after adding the demo.

Questions for 9.4:

1. What does the compiler need to accept the call `linked_helper_value()` in `headers_compilation_demo.cpp`?
2. What does the linker need later that the compiler did not need at the call site?
3. If `translation_unit_helpers.cpp` is removed from `CMakeLists.txt` but the header is still included, which phase can still succeed and which phase fails?
4. Why must there be one compiled definition of `linked_helper_value()` in the linked program?
5. In your own words, what is the difference between a compile error from a missing declaration and a linker error from a missing definition?

Previous passed lesson:

9.3 translation units is passed.

Passing answer notes:

- A `.cpp` file is the usual starting point for a translation unit.
- Before type-checking, included header contents are expanded into the `.cpp`.
- A header is normally included into a translation unit, not compiled as its own translation-unit starting point.
- `headers_compilation_demo.cpp` can compile a call to `helper_translation_unit_name()` because the included header provides the declaration, even though the function body is in another `.cpp`.
- The linker connects separately compiled object files, resolving a call in one object file to the definition in another.

Previous passed lesson:

9.2 declarations vs definitions is passed.

Passing answer notes:

- A function declaration gives the compiler the function name, return type, and parameter types.
- A function definition provides the actual body/implementation.
- Matching declarations can appear more than once because a declaration is only a promise/signature. It does not create the function body or allocate storage for the function.
- Multiple `.cpp` files can safely learn the same interface from a shared header.
- A normal non-inline function must have one implementation in the linked program. Multiple conflicting implementations for the same function name/signature would break the one-definition expectation and produce a linker error.
- At a call site, a visible declaration is enough for compilation, but the final linked program still needs the actual definition compiled into the target.

Next lesson to prepare:

- 9.3 Translation units.

Previous 9.2 handoff:

Important logical blocks:

```cpp
// Declaration.
// It tells the compiler: this function exists with this name,
// parameter list, and return type.
int estimate_object_file_size(int function_count);
```

```cpp
// The same declaration can appear again if it matches exactly.
// Headers rely on this: many .cpp files can see the same declaration.
int estimate_object_file_size(int function_count);
```

```cpp
// Definition.
// It provides the function body.
// For a normal non-inline function, there must be exactly one linked definition.
int estimate_object_file_size(int function_count)
{
    return function_count * 64;
}
```

```cpp
// Use site.
// This only needs a visible declaration while this .cpp is being compiled.
const int estimated_size = estimate_object_file_size(3);
```

A declaration is enough for the compiler to type-check a call. A definition is what creates/provides the actual function body that the linker can connect to that call. Repeating matching declarations is allowed; repeating normal function definitions in multiple linked `.cpp` files is not.

This is different from C# because C# normally does not make you write separate declarations before definitions. In C++, headers commonly carry declarations so separately compiled `.cpp` files can agree about names and signatures.

Build and runtime pass after adding the demo.

Questions for 9.2:

1. What information does a function declaration give the compiler?
2. What extra thing does a function definition provide that a declaration does not?
3. Why can the same matching declaration appear more than once?
4. Why must a normal non-inline function have one implementation in the linked program instead of conflicting implementations in multiple `.cpp` files?
5. At a call site like `estimate_object_file_size(3)`, why is a visible declaration enough for compilation but not enough for the final linked program?

Previous passed lesson:

9.1 `.h` declares, `.cpp` defines is passed.

Passing answer notes:

- `headers_compilation_demo.h` gives `main.cpp` the function declaration/signature: `void run_headers_compilation_demo();`.
- `run_headers_compilation_demo()` is defined in `headers_compilation_demo.cpp`.
- Including the header lets `main.cpp` compile because the declaration is visible.
- Listing `headers_compilation_demo.cpp` in `CMakeLists.txt` makes that source file part of the target, so it is compiled and its object file is available to the linker.
- If the `.cpp` file is missing from the target, the declaration is still visible, but the linker cannot find the function body.
- The `.cpp` includes its own header so the compiler checks that the implementation matches the public declaration.
- Compared with typical C# projects, C++ requires a more explicit split between declarations and definitions, and CMake must be told which `.cpp` files belong to the target.

Next lesson to prepare:

- 9.2 Declarations vs definitions.

Previous 9.1 handoff:

Important logical blocks:

```cpp
// headers_compilation_demo.h
// The header declares the function.
// Other files can include this to learn that the function exists.
#pragma once

void run_headers_compilation_demo();
```

```cpp
// headers_compilation_demo.cpp
// The source file includes its own header, then defines the function.
#include "headers_compilation_demo.h"

void run_headers_compilation_demo()
{
    // implementation lives here
}
```

```cpp
// main.cpp
// main includes the header, so this call type-checks during compilation.
#include "headers_compilation_demo.h"

int main()
{
    run_headers_compilation_demo();
}
```

```cmake
# CMakeLists.txt
# The .cpp file must be part of the target.
# Otherwise the declaration is visible, but the function definition is not linked.
add_executable(rendering_sandbox
    src/main.cpp
    src/headers_compilation_demo.cpp
)
```

The header is a promise: this function exists with this signature. The source file is the implementation: it provides the function body. Including a header does not compile the `.cpp` file; the build system must compile and link the `.cpp` file too.

This is different from C# because C# projects usually discover types/methods from compiled source files in the project. In C++, the compiler processes each `.cpp` separately, so files need declarations from headers before they can call code defined elsewhere.

Build and runtime pass after adding the demo.

Questions for 9.1:

1. What does `headers_compilation_demo.h` give to `main.cpp`?
2. Where is `run_headers_compilation_demo()` actually defined?
3. Why is including the header not enough if `headers_compilation_demo.cpp` is missing from `CMakeLists.txt`?
4. Why does the `.cpp` file include its own header?
5. In C# terms, what part of this workflow is less automatic than a typical C# project?

Previous passed lesson:

8.6 differences from C# classes is passed.

Passing answer notes:

- `CppPlayer player{"original"};` creates an object directly in the local variable, unlike a typical C# class variable that stores a managed reference to an object created with `new`.
- `CppPlayer copy = player;` creates an independent object because ordinary C++ assignment/initialization of class values copies the object unless a reference or pointer is used.
- In C# terms, this is closer to copying a struct value than assigning another class reference.
- C++ forces an explicit choice between value object, reference, pointer, and smart pointer because copying, aliasing, ownership, and lifetime are different for each form.
- The key lifetime difference is deterministic destruction: local C++ objects are destroyed when they leave scope, and explicitly owned dynamic objects are destroyed when their owner releases them. C# garbage collection cleans eligible objects later, not at a deterministic scope boundary.

Next lesson to prepare:

- 9. Headers, source files, and compilation.

Previous 8.6 handoff:

Important logical blocks:

```cpp
// In C++, this declares a real object directly.
// It is not a managed reference like a typical C# class variable.
CppPlayer player{"original"};
```

```cpp
// This copies the object.
// The new object has its own name and health.
CppPlayer copy = player;

copy.rename("independent copy");
copy.damage(25);

// The original player is unchanged by changes to copy.
player.print("original after copy was changed");
copy.print("copy after its own change");
```

```cpp
// Pass by value copies the object.
// Mutating player here mutates only the copy parameter.
void rename_copy(CppPlayer player)
{
    player.rename("copy parameter");
    player.damage(20);
}
```

```cpp
// Pass by reference aliases the original object.
// Mutating player here mutates the caller's object.
void rename_reference(CppPlayer& player)
{
    player.rename("same object through reference");
    player.damage(20);
}
```

```cpp
// Dynamic lifetime and optional aliasing are explicit in C++.
// unique_ptr owns the heap object; the raw pointer only observes it.
std::unique_ptr<CppPlayer> owned_player = std::make_unique<CppPlayer>("owned on heap");
CppPlayer* observing_pointer = owned_player.get();
```

```cpp
// Destruction is deterministic.
// Local objects are destroyed at scope exit.
// The object owned by unique_ptr is destroyed when the unique_ptr is destroyed.
```

In C#, class variables usually hold managed references and object lifetime is controlled by the garbage collector. In C++, a class object can live directly as a value, copying is explicit behavior, aliasing requires references or pointers, and ownership/lifetime must be modeled deliberately.

Build and runtime pass after adding the demo.

Questions for 8.6:

1. In `CppPlayer player{"original"};`, what exists directly in the local variable, and how is that different from a typical C# class variable?
2. Why does `CppPlayer copy = player;` create an independent object instead of another reference to the same object?
3. In C# terms, why is `CppPlayer copy = player;` closer to copying a struct value than assigning another class reference?
4. Why does C++ force you to choose explicitly between value object, reference, pointer, and smart pointer instead of making every class variable a managed reference?
5. What is the C++ class lifetime rule that most differs from C# garbage-collected class objects?

Previous passed lesson:

8.5 inheritance and virtual functions is passed.

Passing answer notes:

- `DrawCommand` is abstract because it has at least one pure virtual function.
- `submit_command(const DrawCommand& command)` takes a reference, so it remains bound to the original derived object and does not copy/slice it.
- `command.execute()` calls the derived implementation because `execute()` is virtual and the call dispatches through the base reference to the real object.
- `std::vector<std::unique_ptr<DrawCommand>>` stores pointers because `DrawCommand` values cannot exist when the base class is abstract, and storing base values would slice derived objects even if the base class were concrete.
- `DrawCommand` needs a virtual destructor because objects are destroyed through `DrawCommand*`; the derived destructor must run first, followed by the base destructor.
- This is similar to C# interface/base-class dispatch in that calls through the base contract reach the derived implementation. The C++-specific concerns are reference/pointer-based polymorphism, avoiding object slicing, explicit `virtual`/`override`, ownership through `std::unique_ptr`, and virtual destructors for deletion through a base pointer.

Next lesson to prepare:

- 8.6 Differences from C# classes.

Previous 8.5 handoff:

Important logical blocks:

```cpp
// Base interface.
// Any draw command must provide these operations.
class DrawCommand
{
public:
    // Virtual because objects may be destroyed through DrawCommand*.
    virtual ~DrawCommand() = default;

    // Pure virtual: no base implementation, derived classes must implement it.
    virtual void execute() const = 0;
    virtual int estimated_pixels() const = 0;
};
```

`DrawCommand` is abstract because it has pure virtual functions.

```cpp
// Concrete derived implementation.
// final means no further class can inherit from SpriteCommand.
class SpriteCommand final : public DrawCommand
{
public:
    // override asks the compiler to verify this really overrides a base virtual function.
    void execute() const override;
    int estimated_pixels() const override;
};
```

`SpriteCommand` inherits from `DrawCommand` and provides the required implementations.

```cpp
// The parameter type is the base class.
// The real object can still be ClearCommand, SpriteCommand, or another derived type.
void submit_command(const DrawCommand& command)
{
    // Virtual dispatch: calls the override belonging to the real object.
    command.execute();
}
```

If the real object is a `ClearCommand`, `ClearCommand::execute()` runs. If the real object is a `SpriteCommand`, `SpriteCommand::execute()` runs.

```cpp
// Store owning pointers to the base type.
// This allows one vector to own different derived command types.
std::vector<std::unique_ptr<DrawCommand>> frame_commands;

frame_commands.push_back(std::make_unique<ClearCommand>("black"));
frame_commands.push_back(std::make_unique<SpriteCommand>("enemy.png", 48, 48));
```

The vector stores owning pointers to the base type because `DrawCommand` is abstract and because different derived object types can have different sizes and data members.

```cpp
// When this unique_ptr is destroyed, it deletes through DrawCommand*.
// The base destructor must be virtual so the derived destructor runs first.
std::unique_ptr<DrawCommand> command = std::make_unique<SpriteCommand>("hud.png", 320, 40);
```

This differs from C# because C++ classes are value types by default when used as ordinary objects. Polymorphism only happens through references or pointers, and virtual behavior must be requested with `virtual`/`override`.

Build and runtime pass.

Questions for 8.5:

1. What makes `DrawCommand` an abstract base class?
2. Why does `submit_command(const DrawCommand& command)` call the derived `execute()` implementation instead of always calling a base implementation?
3. In `std::vector<std::unique_ptr<DrawCommand>>`, what two concrete problems would happen if we tried to store `DrawCommand` values directly instead?
4. Why should `DrawCommand` have a virtual destructor?
5. In this demo, which parts are similar to C# interface/base-class dispatch, and which parts are specifically C++ concerns?

Executable flow:

- `src/main.cpp` may still need to be switched back from the final C++ fundamentals demo to `run_rendering_demo()` during the first CPU renderer restart step.
- `src/lifetime_demo.cpp` contains the first fundamentals lesson.
- `src/pointers_demo.cpp` contains the completed pointers/references chapter.
- `src/stack_heap_demo.cpp` contains the completed stack vs heap chapter.
- `src/smart_pointers_demo.cpp` contains the completed smart pointers chapter.
- `src/value_semantics_demo.cpp` contains the completed value semantics, copy, and move chapter.
- `src/const_demo.cpp` contains the completed `const` chapter.
- `src/stl_containers_demo.cpp` contains the completed STL containers chapter.
- `src/classes_demo.cpp` contains the completed classes chapter.
- `src/headers_compilation_demo.cpp` contains the completed headers/source-files/compilation chapter.
- `src/translation_unit_helpers.cpp` supports the headers/source-files/compilation chapter as a second compiled `.cpp` file.
- `src/cmake_demo.cpp` contains the completed CMake basics chapter.
- `src/lambdas_demo.cpp` contains the completed lambdas chapter.
- `src/templates_demo.cpp` contains the completed templates chapter.
- `src/performance_memory_demo.cpp` contains the completed performance and memory layout chapter.
- `src/concurrency_demo.cpp` contains the completed basic concurrency chapter.
- `src/tooling_debugging_demo.cpp` contains the final C++ fundamentals tooling/debugging material.
- `src/rendering_demo.cpp` contains the CPU renderer work behind `run_rendering_demo()`.

Rendering progress is now active again. The next lessons should follow the CPU/software renderer roadmap with frequent visible output and short verification checks.

## Decision notes

There was a learning-path collision earlier: rendering exploration moved ahead before the planned C++ fundamentals were covered. That pause is now over. Keep the old fundamentals demos available, but the active learning path has returned to the primitive CPU renderer.

## Next learning milestone

Keep `main.cpp` tiny. The next milestone is not a graphics API yet; it is a practical CPU renderer restart that reuses the existing PPM/image-buffer foundation and then cleans up rasterization.
