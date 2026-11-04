# Volumetrics Renderer

A C++20 / DirectX 12 learning project whose intended result is a usable scene renderer with editable volumetric fog and lighting.

Repository: [KostYer/Volumetrics-Renderer](https://github.com/KostYer/Volumetrics-Renderer).

## Goal and scope

Build the regular scene renderer first: primitives, imported meshes with materials, lights, a skybox, and a forward rendering path. Establish scene color/depth rendering and a small amount of useful post-processing before adding volumes.

Then add bounded fog volumes, density/noise generation, light scattering, and editing tools. The result should let us place volumes in a scene, adjust their shape and density, change noise seeds and settings, inspect the underlying 3D data, and see how light travels through the fog.

Initial surface materials are deliberately non-PBR: base color/textures, diffuse lighting, and a simple specular model when introduced. PBR materials, a deferred renderer, a general-purpose game engine, and unrelated C++ exercises are outside the current plan.

This is a learning project with a substantial renderer as its outcome. Features must remain understandable in small steps; progress is measured by both working behavior and demonstrated understanding.

## Learning contract

These rules govern every implementation and teaching block. They replace the previous project's lesson rules.

The user explicitly requested a complete **pre-learning preparation refactor with a summary and no questions**. That setup task is recorded below; it does not count as a lesson or change the contract for subsequent learning blocks.

1. **One logical step per block.** A block adds or inspects one coherent behavior that can be followed in code and concept. A roadmap milestone is a group of blocks, not permission to implement it all at once.
2. **Explain each block with text and code.** State the problem, what changed, and the expected visible/runtime result. Identify the few relevant files/functions, explain the essential data/control flow, and include short code snippets from the actual implementation. Explain why the important lines exist. Stay to the point.
3. **Keep it practical.** Include a normal case and a useful edge/diagnostic case where relevant. Prefer a visible result; a necessary infrastructure block must explain what it enables and be followed by a visible use. Do not add a framework just to teach syntax.
4. **Use the learner's background.** The learner knows C# and Unity shader/rendering concepts. Use those comparisons when helpful, while explaining explicit C++/DirectX ownership, layout, synchronization, and binding differences. Do not restart C++ fundamentals.
5. **Verify after every block.** Choose **1-10 questions** based on the critical concepts in that block. Announce the total and ask the first question after the explanation; do not wait for a separate request for questions. Do not force every block to have three questions or add filler to reach a count.
6. **Ask one question at a time.** Label each main question **Question i/N**, for example **Question 1/8**. Show only the current question. Follow-up discussion and retries keep the same number. Distinguish this question numbering from the block ID.
7. **Grade strictly and fairly.** Accept answers only when the important mechanism, relationships, and consequences are correct. Familiar terminology alone is insufficient. Acknowledge correct parts, identify the missing or incorrect part, and keep the question active. Do not pass half answers or misunderstandings. Do not penalize spelling mistakes when the intended technical meaning is clear.
8. **Make questions useful.** Test a prediction, a bug diagnosis, data flow, ownership, or an explanation of a mechanism. Avoid leading questions that contain the answer, yes/no checks, and repeated tests of an already-proven fact. Questions must be answerable from the block explanation and code. If new knowledge is required, teach it first.
9. **Handle confusion without advancing.** Clarify what is being asked. If requested, do not give away the answer. If the learner needs the concept taught again, explain it and then use a fresh focused check to establish understanding. A supplied answer is not itself evidence that the learner understands it.
10. **Finish, record, and stop.** After all questions pass, explicitly confirm that the block is complete and update the Current handoff. Start the next block only after the learner says "go next" or similarly gives an explicit instruction. A request for an outline, clarification, or status does not authorize implementing the next lesson.
11. **Respect explicit skips.** If the learner asks to skip a question or block, do so and record the skipped concept as unverified. Never call it passed. A vague continuation during an active question does not silently skip it.
12. **Preserve continuity.** Keep one current handoff with the block ID, implementation status, verification evidence, chosen question count, passed count, exact active question, and any gap awaiting correction. Update it after each graded answer or question change. Do not lose the active question between turns or compacted conversations.
13. **Keep scope stable.** Follow the agreed roadmap. Do not substitute unrelated lessons, silently reorder major milestones, or treat optional features as requirements. Small implementation choices can be made within the active block; explain any necessary change in direction.
14. **Keep claims honest.** Distinguish C++ build success, shader compilation, runtime/visual checks, and the learner's understanding. Do not claim a visual check from compilation alone. Run checks appropriate to the change; avoid unnecessary tests that merely repeat the implementation.

### Block handoff format

Use IDs such as `1.1` for milestone 1, block 1. When entering a milestone, outline its small blocks before implementing the first one. Choose each block's question count when that block is prepared; do not pre-generate all lessons or quizzes.

Keep the following information together in Current handoff:

- Milestone and block ID/name; planned blocks in the current milestone.
- Concrete problem, added/inspected behavior, and expected visible result.
- Essential files/functions, concise explanation, and crucial code snippets.
- Normal and edge/diagnostic cases and what they establish.
- Build/shader/runtime status with the actual evidence and limitations.
- Verification: passed count / chosen total, current question verbatim, and unresolved misunderstanding if any.
- Completion or explicit skip, followed by the next proposed block.

Keep completed progress as short factual notes. Do not grow this README into an archive of old conversations or contradictory instructions. `AGENTS.md` directs future work back to this contract.

## Roadmap

This is the agreed direction, not a claim that these features already exist. Each milestone will be split into small logical blocks when we reach it.

| Milestone | Focus | Observable result / completion target |
| --- | --- | --- |
| 1. Primitive scene foundation | Verify the inherited DirectX application; establish reusable primitive geometry, object transforms, camera behavior, depth, and a clear forward draw path. Introduce structural changes only in explained blocks. | A stable scene of independently placed primitives, viewed with the camera. Existing working features are reused rather than taught again without purpose. |
| 2. Imported objects and non-PBR materials | Load mesh and image files; handle submeshes, indices, normals, UVs, material assignments, and reusable textures. Add material parameters and texture sampling/mip support in focused blocks. Select an asset format/loader when needed. | Several imported objects with distinct materials render correctly together. Missing/invalid assets have understandable diagnostics. |
| 3. Scene lighting | Correct normal transforms; simple diffuse/specular surface shading; directional, point, and spot lights introduced separately. Add a basic shadow-map path as a separate sequence for later fog/light occlusion. | A non-PBR scene with multiple editable light parameters and a visible shadow-casting light. |
| 4. Skybox and complete forward scene rendering | Add a skybox, render scene color and depth into usable targets, establish HDR scene color, and make pass order/resource transitions explicit. Handle opaque, cutout, and basic transparent material cases in separate blocks where needed. | Imported objects, primitives, lights, shadows, and sky render together through a coherent forward pipeline that can support a volume pass. |
| 5. Small post-processing stage | A fullscreen pass, exposure, tone mapping, and correct final display conversion. A small optional effect such as bloom may follow if useful. | A scene rendered through an inspectable color-processing path. Optional effects do not delay the volume work. |
| 6. First bounded fog volume | Define volume bounds and transforms; reconstruct view rays; intersect rays with the bounds; march a constant-density medium; integrate transmittance; limit marching against scene depth and composite with scene color. | Fog occupies a real region, works with the camera inside/outside, and is correctly hidden by opaque scene geometry. |
| 7. Procedural density and 3D data inspection | Generate/sample a 3D density field; deterministic seeds; noise scale, frequency, octaves, thresholds, and animation introduced incrementally. Build slice views and density debug rendering alongside generation. | A reproducible, nonuniform fog volume whose underlying 3D density can be inspected directly. |
| 8. Volumetric lighting | Add scattering, extinction controls, phase/directionality, and light integration in small blocks. Connect scene shadowing to the medium and then support the selected additional light types. | Fog reacts to scene lights and occluders, producing visible light shafts and directional scattering. |
| 9. Volume editing workflow | Introduce UI plumbing in a focused block, then selection, bounds/transform editing, density/scattering controls, noise/seed controls, debug views, and save/load presets. Earlier temporary controls are consolidated here. | Place and tune volumes interactively, inspect slices/bounds/ray-march output, and save/reload a reproducible scene setup. |
| 10. Quality, performance, and integration | Measure GPU costs and image artifacts; tune step counts and early termination; introduce lower-resolution rendering, depth-aware upsampling, or temporal techniques only as justified blocks. Test interacting/multiple volumes in an integrated scene. | A representative imported scene with editable fog and lighting, documented quality/performance tradeoffs, and stable camera/depth behavior. |

Debug visualization and adjustable parameters accompany the relevant volume blocks; they are not all postponed until milestone 9. Milestone 9 turns them into a coherent editing workflow. Full PBR remains outside this plan.

## Existing foundation

The application is organized into the modules below. It already contains:

- A Win32 window and DirectX 12 device, swap chain, command recording, presentation, and resize handling.
- Indexed cube and pyramid geometry, camera controls, depth testing, and a back-face culling toggle.
- Basic directional lighting, a procedural checker texture, and per-draw transforms/tints.
- UV tiling, WRAP/CLAMP addressing, and point/bilinear sampling controls.
- Per-frame command allocators and frame/draw constant buffers protected by fence values.

These are inherited mechanisms, not a finished scene renderer. Imported meshes/materials, a skybox, the full lighting system, offscreen/post-processing pipeline, volumes, and editor are still roadmap work.

The previous learning track is complete through texture filtering. Its long README and standalone C++/CPU-renderer exercises have been removed from the working project; the initial Git commit preserves them.

## Preparation refactor

The old `src/directx_sandbox.cpp` mixed window management, scene changes, geometry generation, GPU ownership, and shader source in one file. It has been replaced by these modules so future changes have a clear home:

| Location | Responsibility |
| --- | --- |
| `src/platform/windows_app.cpp` | Window lifetime, messages, keyboard/mouse polling, and the application loop. |
| `src/scene/` | CPU scene objects, camera movement, animation, and toggle state. Receives an `InputState` snapshot; does not call Win32 or DirectX. |
| `src/math/` | Object/view/projection matrices and matrix multiplication. |
| `src/assets/` | CPU vertex/index arrays for primitives and checker pixels. Geometry generation does not allocate GPU resources. |
| `src/renderer/renderer.h` | The GPU resource owner and its initialize/render/resize interface. |
| `src/renderer/renderer.cpp` | Device/swap-chain lifecycle, frame recording, depth/back buffers, resize, and fence synchronization. |
| `src/renderer/renderer_resources.cpp` | Mesh/texture uploads, descriptors, and mapped constant-buffer allocation. |
| `src/renderer/renderer_constants.cpp` | Conversion of scene data into shader constants and writes into the available frame's buffers. |
| `src/renderer/renderer_pipeline.cpp` | Root signature, static samplers, input layout, and pipeline states. |
| `src/renderer/gpu_types.h`, `dx12_helpers.*` | GPU layouts, per-frame resources, and small DirectX helpers. |
| `shaders/scene.hlsl` | Vertex and pixel shader source. CMake embeds it in a generated header; the existing runtime shader compiler still compiles it during initialization. |
| `tests/` | CPU regression checks and an optional hidden-window GPU smoke test. |

The application polls input and calls `renderer.render(poll_input())`. The renderer waits until its current frame's GPU work is finished, updates its CPU scene, converts scene values into frame/draw constants, binds resources, draws, and signals the fence. `FrameResources` still owns both constant buffers and its command allocator; the extraction preserves their shared reuse boundary.

```cpp
// CPU data can be generated without a GPU device.
MeshData make_cube_mesh();

// Renderer creates and owns the corresponding GPU buffers.
cube_mesh_ = upload_mesh_geometry(make_cube_mesh());
```

```cpp
// Scene update is independent of Windows input polling.
scene_.update(input);
update_draw_constants(); // Packs scene data into the current frame's mapped buffers.
```

Both constant-buffer types now use one allocation/mapping helper. Mesh uploads reject empty data, invalid indices, and oversized buffer views. The window stores its own application pointer instead of using a global renderer pointer. Resource owners cannot be copied accidentally, and renderer shutdown catches GPU-wait exceptions so cleanup does not throw during exception unwinding.

The preparation preserved the inherited cube/pyramid demo and controls. This is still a fixed two-object scene with frame-based animation/movement, 16-bit indices, and one checker texture. Block 1.1 constrains border/corner resizing to a 16:9 client area, fits maximize to that ratio, and corrects the projection for the actual viewport aspect ratio. General scene editing, a conventional field-of-view/near/far camera, imported assets, and additional rendering features belong to later learning blocks. There is no general engine framework or asset manager yet.

## Build and run

Requirements: Windows, a DirectX 12-capable adapter, Visual Studio C++ tools with the Windows SDK, CMake 3.25+, and Ninja. Use Rider's Visual Studio toolchain or an initialized Visual Studio developer shell.

```powershell
cmake --preset debug
cmake --build --preset debug
.\out\build\debug\volumetrics_renderer.exe
```

For the Visual Studio Build Tools installation used on this machine, an ordinary PowerShell can invoke the developer environment for a build:

```powershell
cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --preset debug && cmake --build --preset debug'
```

`debug`, `release`, and `debug-asan` presets are available. `debug-directx` is a compatibility preset with its own build folder. `directx_sandbox` remains a compatibility build target that builds `volumetrics_renderer`; the executable is now **`volumetrics_renderer.exe`**. Update any IDE run configuration that points at the old executable. Generated outputs stay under ignored `out/`.

In Rider, select the **`volumetrics_renderer`** CMake Application run configuration. Old build folders may still contain `directx_sandbox.exe`; building the compatibility target does not update that obsolete executable. Its window title is `DirectX 12 Triangle - C++ Rendering Journey`; the current application's title is `Volumetrics Renderer`. Stop an already-running old instance and launch the current executable to see source changes.

CMake builds the CPU code as `scene_core`, GPU code as `renderer_dx12`, and the Windows executable as `volumetrics_renderer`. Options use the project prefix: `VR_ENABLE_ASAN` and `VR_ENABLE_GPU_TESTS`; obsolete `CPPRJ_` options were removed. Shader edits regenerate the embedded source on the next build, so running the executable does not depend on the working directory containing a shader file.

CPU tests are built by default (`BUILD_TESTING=ON`):

```powershell
ctest --test-dir out/build/debug --output-on-failure
```

The optional GPU test requires a working DirectX 12 adapter. It initializes the renderer in a hidden window, compiles shaders, draws multiple frames with sampler/culling changes, tests minimize/restore and resize, and checks for debug-layer errors when the layer is available:

```powershell
cmake --preset debug -DVR_ENABLE_GPU_TESTS=ON
cmake --build --preset debug
ctest --test-dir out/build/debug --output-on-failure
```

The earlier `debug-asan` build could not link because this MSVC installation lacks `clang_rt.asan_dynamic_runtime_thunk-x86_64.lib`. The refactor does not install that component, and ASan has not been reverified. Normal debug/release builds do not need it.

| Control | Current behavior |
| --- | --- |
| W/S, A/D, Q/E | Move forward/back, strafe, and move down/up |
| Hold left mouse button and move horizontally | Camera yaw |
| R | Reset camera |
| C | Toggle back-face culling |
| T | Toggle pyramid UV scale between 1x1 and 3x2 |
| M | Toggle pyramid WRAP/CLAMP addressing |
| F | Toggle pyramid point/bilinear filtering |

The pyramid starts with 1x1 UVs, WRAP, and bilinear filtering. The cube uses point filtering as a reference. These temporary controls belong to the inherited demo; the editor will be introduced in later blocks.

## Current handoff

- **State:** preparation refactor complete; milestone 1 has started with the user-requested resize distortion fix.
- **Current block:** **1.1 - Fixed-aspect window resizing and projection**, implemented and explained; learner verification pending. The user clarified that the window itself should keep its starting ratio; the initial freely resizable interpretation did not meet that request.
- **Milestone 1 planned blocks:** 1.1 fixed-aspect window resizing and projection; 1.2 reusable primitive draws; 1.3 independent object transforms; 1.4 camera movement/timing; 1.5 depth and forward draw-path validation. Reuse inherited mechanisms; inspect or change them only for a concrete purpose.
- **Completed baseline:** the previous texture-coordinate, address-mode, filtering, and frame-resource safety questions were passed. Do not restart those lessons automatically.
- **Preparation changes:** replaced the single DirectX source with the platform/scene/math/assets/renderer/shader modules above; consolidated constant-buffer allocation, clarified ownership, added upload validation and regression checks, and updated the build targets. No roadmap rendering features were added.
- **Block 1.1 problem/result:** the user wants the window to retain its original 960x540 (16:9) shape when dragging its borders/corners. `WM_SIZING` now adjusts the proposed outer rectangle to preserve that client ratio, excluding decorations, with a 320x180 minimum. Maximize fits/centers the matching rectangle in the monitor work area. Dimension rounding is to whole pixels. Programmatic/snap resizing is not intercepted by `WM_SIZING`; the renderer still uses the actual viewport ratio to avoid stretching.
- **Essential code/data flow:** `src/platform/windows_app.cpp` handles `WM_SIZING` by calling `constrain_window_sizing(window, w_param, *reinterpret_cast<RECT*>(l_param), {window_width, window_height})` and returning `TRUE`. `src/platform/window_aspect.cpp` subtracts frame padding, computes the dependent dimension with `MulDiv(height, aspect.cx, aspect.cy)` or its inverse, restores padding, and keeps the opposite corner anchored. `WM_GETMINMAXINFO` calls `constrain_window_limits` for minimum size and aspect-correct maximize. The accepted size reaches `WM_SIZE`, then `Renderer::resize` resizes buffers/viewport. Projection remains `X = frame.projection_scale / aspect_ratio`, `Y = frame.projection_scale`, where aspect uses actual width/height with float casts. Window constraints control allowed shape; projection controls how camera-space geometry maps into the viewport. A fixed nonsquare window still needs aspect-correct projection. Zero-sized/minimized windows skip rendering.
- **Normal/diagnostic cases:** changing client height from 540 to 360 should change width from 960 to 640. Wide/tall drag proposals are corrected rather than allowed; all eight handles preserve the opposite anchor. `tests/window_resize_tests.cpp` checks wide/tall/undersized proposals for all eight handles, applies them to a real hidden Win32 window and checks actual client ratios, plus minimum/maximize limits and monitor fit. Existing CPU projection checks and GPU smoke continue to cover arbitrary viewport shapes and minimize/restore.
- **Block 1.1 verification evidence:** debug and debug-directx configure/build passed; all three CTest tests passed in each preset (`renderer_core`, `window_resize`, `renderer_gpu_smoke`). GPU smoke compiled shaders at runtime and passed debug-layer validation. The updated application was launched and its initial screenshot showed proportionate meshes. Interactive drag automation was inconclusive: detected concurrent user input, then reported `foreground window did not report a process id`; no claim of a completed automated drag or maximize visual check. Window-constraint evidence comes from the Win32 tests, not screenshots. Release was last verified during preparation; ASan retains the environment limitation above.
- **Launch diagnosis:** the earlier old-title screenshot corresponded to a confirmed running obsolete `out/build/debug-directx/directx_sandbox.exe`. Corrected saved local Rider configurations to launch `volumetrics_renderer`. Latest pre-change process inspection found no renderer running; Rider's saved selection was `volumetrics_renderer`. Both current debug executables now contain the window-level constraint; launch the rebuilt executable to see it.
- **Questions:** **0/2 passed**. Active **Question 1/2:** "If the client area is 960x540 and you drag only the bottom edge to make its height 360, what client width should the window handler choose, and should it change any mesh transforms?" This replaces the unanswered question about freely resizing width because the user clarified the desired behavior; no question was passed or silently skipped. No learner misunderstanding recorded. The preparation summary had no questions and was not a passed or skipped lesson.
- **Next action:** wait for the answer to Question 1/2, grade it under the Learning contract, and preserve progress here. After both questions pass, record completion and stop; propose 1.2 only when requested.
