# Volumetrics Renderer

A C++20 / DirectX 12 learning project whose intended result is a usable scene renderer with editable volumetric fog and lighting.

Repository: [KostYer/Volumetrics-Renderer](https://github.com/KostYer/Volumetrics-Renderer).

## Goal and scope

Build a functional renderer for scenes composed in Blender: import geometry and placement first, then support materials, lights, a skybox, and a coherent forward rendering path. Establish scene color/depth rendering and a small amount of useful post-processing before adding volumes. The rendering minicourse is already complete; more procedural cubes/pyramids are not new course work.

The authoring workflow is **Blender -> glTF 2.0 binary (.glb) -> renderer**. Start with one small static scene made from primitives in Blender. Bring its geometry into the renderer incrementally, first one mesh and then the authored composition. Later, use the same import path for a richer Blender scene containing downloaded assets such as trees. Do not create that second scene or a scene-switching system yet.

Blender owns modeling and scene composition. The renderer owns GPU resources, supported material/shader implementations, lighting, camera navigation, and eventually fog controls. Add only the scene data needed by each feature: mesh references, object transforms, material assignments, and later lights. A hierarchy can initially be traversed to produce world transforms and a draw list; a general editor or engine framework is not a prerequisite.

glTF carries geometry, node transforms, and standardized material data; it does not carry arbitrary Blender shader graphs as executable HLSL. Initially use a plain fallback material, then map supported base-color values/textures and transparency settings into our own shader-backed materials. Using glTF does not require implementing its full PBR model. Advanced procedural Blender appearances may need baking later. Reference: [Blender glTF exporter](https://docs.blender.org/manual/en/5.3/addons/scene_gltf2.html), [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html).

Then add bounded fog volumes, density/noise generation, light scattering, and editing tools. The result should let us place volumes in a scene, adjust their shape and density, change noise seeds and settings, inspect the underlying 3D data, and see how light travels through the fog.

Initial surface materials are deliberately non-PBR: base color/textures, diffuse lighting, and a simple specular model when introduced. PBR materials, a deferred renderer, a general-purpose game engine, and unrelated C++ exercises are outside the current plan.

This is a learning project with a substantial renderer as its outcome. Features must remain understandable in small steps; progress is measured by both working behavior and demonstrated understanding.

## Learning contract

These rules govern every implementation and teaching block. They replace the previous project's lesson rules.

The user explicitly requested a complete **pre-learning preparation refactor with a summary and no questions**. The fixed-aspect resizing fix was also pre-course utility work. Neither counts as a lesson or changes the contract for subsequent learning blocks. The resize quiz was withdrawn when the user clarified this scope.

1. **One logical step per block.** A block adds or inspects one coherent behavior that can be followed in code and concept. A roadmap milestone is a group of blocks, not permission to implement it all at once.
2. **Explain each block with text and code.** State the problem, what changed, and the expected visible/runtime result. Identify the few relevant files/functions, explain the essential data/control flow, and include short code snippets from the actual implementation. Explain why the important lines exist. Stay to the point.
3. **Keep it practical.** Include a normal case and a useful edge/diagnostic case where relevant. Prefer a visible result; a necessary infrastructure block must explain what it enables and be followed by a visible use. Do not add a framework just to teach syntax.
4. **Use the learner's background.** The learner knows C# and Unity shader/rendering concepts. Use those comparisons when helpful, while explaining explicit C++/DirectX ownership, layout, synchronization, and binding differences. Do not restart C++ fundamentals.
5. **Verify after every block.** Choose **1-10 questions** based on the critical concepts in that block. For explanation-only blocks, announce the total and ask the first question immediately after the explanation. For blocks with learner coding, begin the practical assignment immediately after teaching, review the learner's change and its behavior, then automatically start the remaining question checks. Do not wait for a separate request for verification. Do not force every block to have three questions or add filler to reach a count.
6. **Ask one question at a time.** Label each main question **Question i/N**, for example **Question 1/8**. Show only the current question. Follow-up discussion and retries keep the same number. Distinguish this question numbering from the block ID.
7. **Grade strictly and fairly.** Accept answers only when the important mechanism, relationships, and consequences are correct. Familiar terminology alone is insufficient. Acknowledge correct parts, identify the missing or incorrect part, and keep the question active. Do not pass half answers or misunderstandings. Do not penalize spelling mistakes when the intended technical meaning is clear.
8. **Make questions useful.** Test a prediction, a bug diagnosis, data flow, ownership, or an explanation of a mechanism. Avoid leading questions that contain the answer, yes/no checks, and repeated tests of an already-proven fact. Questions must be answerable from the block explanation and code. If new knowledge is required, teach it first.
9. **Handle confusion without advancing.** Clarify what is being asked. If requested, do not give away the answer. If the learner needs the concept taught again, explain it and then use a fresh focused check to establish understanding. A supplied answer is not itself evidence that the learner understands it.
10. **Finish, record, and stop.** After the assigned practical work and all questions pass, explicitly confirm that the block is complete and update the Current handoff. Start the next block only after the learner says "go next" or similarly gives an explicit instruction. A request for an outline, clarification, or status does not authorize implementing the next lesson.
11. **Respect explicit skips.** If the learner asks to skip a question or block, do so and record the skipped concept as unverified. Never call it passed. A vague continuation during an active question does not silently skip it.
12. **Preserve continuity.** Keep one current handoff with the block ID, implementation status, verification evidence, chosen question count, passed count, exact active question, and any gap awaiting correction. Update it after each graded answer or question change. Do not lose the active question between turns or compacted conversations.
13. **Keep scope stable.** Follow the agreed roadmap. Do not substitute unrelated lessons, silently reorder major milestones, or treat optional features as requirements. Small implementation choices can be made within the active block; explain any necessary change in direction.
14. **Keep claims honest.** Distinguish C++ build success, shader compilation, runtime/visual checks, and the learner's understanding. Do not claim a visual check from compilation alone. Run checks appropriate to the change; avoid unnecessary tests that merely repeat the implementation.

### Learner coding within a block

- **Teach unfamiliar mechanisms before assigning their use.** The assistant explains and demonstrates new concepts and handles unfamiliar API setup, using short examples from the real code. The learner applies mechanisms already explained; discovering unseen APIs or file formats is not the assignment.
- **Assign a necessary part of the renderer.** Use a bounded implementation, adaptation of an existing path, or diagnosis/fix of a real problem. Do not add disposable features, redundant abstractions, extra procedural objects, or intentionally break the main renderer to manufacture practice. An isolated snippet or prediction question can illustrate a hypothetical bug.
- **Make the task concrete.** Identify the exact file/function, inputs, expected behavior, relevant existing example, and normal/diagnostic acceptance checks. Explain every new requirement first. Leave the assigned implementation for the learner; do not provide its finished solution or silently complete it while waiting.
- **Review before taking over.** Ask for a prediction of the result, inspect the learner's changes, and run appropriate checks. If the result is wrong, give focused feedback or progressively stronger hints and let the learner revise. Explain a full solution when requested, but do not count a supplied solution as demonstrated understanding.
- **Use exercises where they fit.** Some blocks are explanation and questions only; others can be mostly learner implementation. There is no coding quota. Keep questions focused on mechanisms not already demonstrated by the practical work; do not repeat an already-proven fact just to fill a quiz.
- **Keep one active task.** Present one practical assignment at a time, then one question at a time. Record exercise status separately from question progress, including what the learner must do next, hints given, review findings, and verification gaps. A prerequisite such as supplying the first Blender export is preparation, not a passed lesson or a coding exercise.

The normal sequence is: teach/demonstrate -> learner implements a bounded real change when appropriate -> review and check behavior -> focused questions -> record completion and stop. Desaturation was a completed side quest outside this sequence: it does not pass, skip, or renumber any roadmap block, including milestone 5. Reuse its code where relevant instead of recreating it for practice.

### Block handoff format

Use IDs such as `1.1` for milestone 1, block 1. When entering a milestone, outline its small blocks before implementing the first one. Choose each block's question count when that block is prepared; do not pre-generate all lessons or quizzes.

Keep the following information together in Current handoff:

- Milestone and block ID/name; planned blocks in the current milestone.
- Concrete problem, added/inspected behavior, and expected visible result.
- Essential files/functions, concise explanation, and crucial code snippets.
- Normal and edge/diagnostic cases and what they establish.
- Build/shader/runtime status with the actual evidence and limitations.
- Practical work: assistant/learner responsibilities, exact active assignment and acceptance checks, status (not assigned / awaiting learner / under review / passed / explicitly skipped), and unresolved feedback. During learner work, quiz status is pending, not passed.
- Verification: passed count / chosen total, current question verbatim, and unresolved misunderstanding if any.
- Completion or explicit skip, followed by the next proposed block.

Keep completed progress as short factual notes. Do not grow this README into an archive of old conversations or contradictory instructions. `AGENTS.md` directs future work back to this contract.

## Roadmap

This is the agreed direction, not a claim that these features already exist. Each milestone will be split into small logical blocks when we reach it.

| Milestone | Focus | Observable result / completion target |
| --- | --- | --- |
| 1. Blender geometry and scene import | Load one static mesh from a GLB using a plain fallback material; then import the authored objects, mesh parts, and node transforms. Handle coordinate conventions, winding, index formats, ownership, and useful import errors in focused blocks. Add the minimal scene/draw data and camera framing needed to inspect the imported composition. Reuse existing GPU/depth mechanisms. | One small Blender-authored scene renders with correct placement and proportions, without procedural demo objects substituting for the import. |
| 2. Shader-backed non-PBR materials | Introduce explicit material assignments and our own shader parameters, first base colors, then UVs/images, reusable textures and mips. Handle multiple materials per mesh and add alpha cutout/double-sided support before foliage needs it. Define supported glTF material mapping and clear fallbacks. | The same imported scene renders with distinct authored colors/textures through our own materials. |
| 3. Scene lighting | Correct normal transforms; simple diffuse/specular surface shading; directional, point, and spot lights introduced separately. Add one shadow-casting light in separate blocks. Map supported Blender/glTF light data when each light type is ready. | The imported non-PBR scene responds to controllable lighting and visible shadows. |
| 4. Representative scene and complete forward rendering | Once the simple scene works, validate the same importer with a later Blender composition of downloaded models such as trees. Add file selection/reload only when needed then; do not prebuild scene switching. Add a skybox, usable scene color/depth targets, HDR color, and explicit pass order/resource transitions in separate blocks. Add basic transparency when an asset requires it. | A richer imported scene, materials, lights, shadows, and sky work together through a forward pipeline ready for volumes. |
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

The completed desaturation side quest also provides an offscreen scene texture and an optional fullscreen pass. These are existing mechanisms, not a finished scene renderer or passed roadmap milestones. Imported meshes/materials, a skybox, the full lighting system, HDR/display processing, volumes, and editor are still roadmap work.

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

The preparation preserved the inherited cube/pyramid demo and controls. This is still a fixed two-object scene with frame-based animation/movement, 16-bit indices, and one checker texture. The pre-course utility fix constrains border/corner resizing to a 16:9 client area, fits maximize to that ratio, and corrects the projection for the actual viewport aspect ratio. The new course starts with imported geometry. Camera and scene structures will be extended as imported content requires them; there is no general engine framework or asset manager yet.

## Build and run

Requirements: Windows, a DirectX 12-capable adapter, Visual Studio C++ tools with the Windows SDK, CMake 3.25+, and Ninja. Use Rider's Visual Studio toolchain or an initialized Visual Studio developer shell.

```powershell
cmake --preset debug
cmake --build --preset debug
.\out\build\debug\volumetrics_renderer.exe
```

For the Visual Studio Build Tools installation used on this machine, an ordinary PowerShell can invoke the developer environment for a build:

```powershell
cmd /c 'chcp 65001 >nul && call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --preset debug && cmake --build --preset debug'
```

`debug`, `release`, and `debug-asan` presets are available. `debug-directx` is a compatibility preset with its own build folder. `directx_sandbox` remains a compatibility build target that builds `volumetrics_renderer`; the executable is now **`volumetrics_renderer.exe`**. Update any IDE run configuration that points at the old executable. Generated outputs stay under ignored `out/`.

Keep the console encoding consistent between CMake configuration and compilation on this localized MSVC installation: use `chcp 65001` for both. A mismatched `/showIncludes` prefix caused Ninja to record zero header dependencies, so ordinary incremental builds could link files compiled with different `Renderer` layouts. To repair an affected folder, configure it again in UTF-8 and build that same preset with `--clean-first`. On 2026-11-10 this repaired `debug-directx`; touching `renderer.h` then correctly scheduled all six dependent source files for recompilation. If an IDE regenerates the build with a different encoding, check its configure/build console settings and verify header tracking again.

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
| G | Toggle fullscreen desaturation (currently starts disabled) |

The pyramid starts with 1x1 UVs, WRAP, and bilinear filtering. The cube uses point filtering as a reference. These temporary controls belong to the inherited demo; the editor will be introduced in later blocks.

## Current handoff

- **State (2026-11-12):** the user closed the desaturation side quest and explicitly requested starting the agreed Blender import roadmap with the learner-coding workflow above. Block 1.1 is in preparation, awaiting the user's first scene/export path. No formal block has passed; desaturation counts toward neither milestone 1 nor milestone 5.
- **Preparation:** module refactor and fixed-aspect resizing are pre-course utilities. The resize quiz is withdrawn (0/2 answered, not passed). The attempted extra-cube lesson was rejected as redundant; its source changes were removed and it is not course progress. There is no pending demo quiz.
- **Authoring workflow:** user composes one simple static scene from primitives in Blender and exports GLB. Start importing one mesh, then support the full composition. Later the user can author a separate scene with downloaded assets such as trees. Do not create extra scenes or scene switching now.
- **Planned milestone 1 blocks:** **1.1 first imported mesh** (read one uncompressed triangle mesh from GLB, validate positions/indices, upload and display with a plain fallback material); **1.2 imported placement** (node translation/rotation/scale, coordinate/winding conversion, normal handling as needed); **1.3 full authored composition** (traverse the selected glTF scene, combine parent transforms, support multiple meshes/parts and repeated mesh references with a minimal draw list); **1.4 inspection workflow** (camera framing, conventional projection and movement/timing as needed to navigate imported scenes, useful reload/error behavior for the current file). Keep each block focused; split further if necessary. This is a plan, not implemented functionality.
- **Active preparation:** **1.1 - First imported mesh**. No importer implementation or block explanation has been delivered yet. No `.blend`, `.glb`, or `.gltf` was found in the repository's non-ignored files on 2026-11-12. The user has been asked whether a scene/export already exists and for its local path. Use that scene; if absent, the learner authors one small static composition and exports uncompressed GLB with normals. Do not demand a second scene or generate substitute procedural geometry. Select a small parser and define the supported GLB subset after inspecting the asset. Expected block result: one selected file-authored mesh rendered with a neutral fallback. Split decoding and GPU integration into smaller numbered sub-blocks if needed.
- **Implementation locations:** `src/assets/` for file decoding and validated CPU mesh data; `src/scene/` for imported objects/transforms; `src/renderer/renderer_resources.cpp` for uploads and resource ownership; renderer draw/constants/shader code only as required by the active block. No new importer code or instructional snippets yet.
- **Next milestone order:** shader-backed non-PBR materials -> lighting and shadows -> later representative asset scene/sky/HDR scene targets -> small post-processing stage -> bounded fog -> procedural density -> volumetric lighting -> volume editing -> quality/performance. Add scene management only to meet concrete rendering needs. glTF material values/textures map into our own HLSL; arbitrary Blender shader graphs are not imported as executable shaders.
- **Completed baseline:** texture coordinates, addressing, filtering, and frame-resource safety were already verified in the previous course. Reuse these mechanisms without repeating their lessons. Existing two-object demo remains only as inherited code until import replaces it.
- **Verification evidence:** earlier preparation debug/debug-directx builds and CPU/window/GPU smoke tests passed; runtime shader compilation and debug-layer validation were covered. Earlier resize screenshot showed proportionate meshes; interactive drag/maximize visual automation remained inconclusive. During the abandoned extra-cube attempt, an incremental build missed the changed scene header and mixed incompatible object files; a clean rebuild passed all three tests. Header dependency tracking was suspect then; the UTF-8 repair and subsequent dependency check are recorded below. After removing the extra cube, a clean debug build and all three tests passed again (CPU, window resize, GPU smoke); runtime shader compilation and debug-layer validation passed. No post-rollback visual screenshot was taken. Log: `out/course-replan-check.log`. Release/ASan have not been reverified; ASan retains the missing-runtime-library limitation documented above.
- **Desaturation side quest:** `Renderer::render` now implements scene meshes -> offscreen scene texture -> fullscreen desaturation shader -> back buffer. The mesh loop writes `desaturate_rt_` through its RTV. A transition makes it eligible for pixel-shader reading; switching the output to the back buffer does not erase the scene. Binding its SRV supplies the shader input, and a fullscreen draw runs the effect. Shader embedding, compilation, and fullscreen PSO creation were completed in earlier small steps. No roadmap milestone advanced.
- **Practical work:** no code assignment yet; prerequisite is to supply the existing GLB path or create/export the planned small Blender scene. The assistant will teach unfamiliar decoding and prepare its necessary support. A candidate learner contribution is connecting validated CPU mesh data to the existing upload path after it has been explained; choose the exact bounded task after inspecting the asset and preparing the block. Do not implement the learner's assigned portion in advance.
- **Learner verification:** no active quiz; question count is not chosen until the block is prepared, zero questions passed. No practical code work has been passed. The mistakenly introduced F.1 block/question is withdrawn, not passed or skipped. Asset preparation is not a completed formal block. No new build, shader, or runtime verification was performed for this documentation update.
- **Latest utility debugging (2026-11-10, not a lesson):** investigated the access violation reported after adding `fullscreen_pipeline_state_`. Confirmed zero Ninja header dependencies and an encoding mismatch between the generated include prefix and compiler output. Reconfigured and clean-built `debug-directx` with UTF-8; header-touch dry run and incremental build recompiled all six consumers. The added member remains. Fixed a separate debug-layer error by creating `desaturate_rt_` in `PIXEL_SHADER_RESOURCE`, matching the first barrier after initialization/resize. All three tests passed, including runtime shaders and GPU debug-layer validation. The exact `debug-directx/volumetrics_renderer.exe` stayed running for a four-second hidden startup check, then the check instance was stopped. No visual inspection or original crash stack was captured; stale layouts are the leading explanation, not a stack-confirmed fault. Logs: `out/access-violation-fixed-build.log`, `out/access-violation-incremental-build.log`. Fullscreen composition was unfinished at that point; the side quest is now complete. No roadmap block was advanced.
- **Latest desaturation step:** made desaturation optional with a CPU `bool`, originally true; the current working-tree initializer is false (2026-11-12). `poll_input` maps G to `InputState::desaturation_key`; `Scene::update` toggles once per press and exposes `desaturation_enabled()`. `Renderer::render` updates the scene before choosing the output: enabled uses the offscreen target, its paired resource transitions, and fullscreen draw; disabled draws meshes directly into the back buffer and skips the effect. The offscreen texture remains in `PIXEL_SHADER_RESOURCE` between enabled frames and while bypassed. The bool is not uploaded to HLSL. Resize still refreshes the offscreen SRV after recreation and a GPU wait. Expected result: G switches between grayscale and color, including after resize. Verification: UTF-8 clean `debug-directx` build and all three tests passed. CPU checks cover initial state, press/hold/repress; GPU smoke exercises repeated switching and resize while bypassed followed by re-enabling, with runtime shaders and debug-layer validation passed. No visual inspection or pixel readback; no learner quiz for this side quest.
- **Next action:** obtain the user's GLB path/export, inspect its mesh data, and prepare only the first focused import block. The user has authorized beginning milestone 1, not implementing the entire milestone. Keep the existing 1.1 -> 1.2 -> 1.3 -> 1.4 order. Desaturation is closed as a side quest; its earlier visual-check limitation does not block starting import.
