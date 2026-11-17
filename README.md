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

The user explicitly requested a complete **pre-learning preparation refactor with a summary and no questions**. The fixed-aspect resizing fix was also pre-course utility work. Neither counts as a lesson or changes the contract for subsequent learning blocks. The resize quiz was withdrawn when the user clarified this scope. On 2026-11-12, the user also delegated GLB conversion and model upload as utility work so lessons can focus on rendering. This explicitly skips the import exercise/quiz; it does not establish learner understanding of that code.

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
- The four static objects in `assets/scenes/ObjectsSet1.glb`, camera controls, depth testing, and a back-face culling toggle.
- Inherited basic directional lighting and per-draw transforms/tints populated from authored GLB base colors.
- Imported UVs are retained in mesh data for later material lessons; the current mesh shader uses color and lighting only. Demo-only T/M/F controls were retired with the procedural scene.
- Per-frame command allocators and frame/draw constant buffers protected by fence values.

The completed desaturation side quest also provides an offscreen scene texture and an optional fullscreen pass. The color side quest imports material base-color factors through the existing draw tint. These are existing mechanisms, not a finished scene renderer or passed roadmap milestones. Broader material support, a skybox, the full lighting system, HDR/display processing, volumes, and editor are still roadmap work. Static GLB geometry import is implemented as delegated utility work; it is not a passed lesson.

The previous learning track is complete through texture filtering. Its long README and standalone C++/CPU-renderer exercises have been removed from the working project; the initial Git commit preserves them.

## Preparation refactor

The old `src/directx_sandbox.cpp` mixed window management, scene changes, geometry generation, GPU ownership, and shader source in one file. It has been replaced by these modules so future changes have a clear home:

| Location | Responsibility |
| --- | --- |
| `src/platform/windows_app.cpp` | Window lifetime, messages, keyboard/mouse polling, and the application loop. |
| `src/scene/` | CPU scene objects, camera movement, animation, and toggle state. Receives an `InputState` snapshot; does not call Win32 or DirectX. |
| `src/math/` | Object/view/projection matrices and matrix multiplication. |
| `src/assets/` | GLB decoding and static transform/coordinate conversion into CPU mesh arrays; old procedural helpers remain for regression tests. No GPU allocation. |
| `src/renderer/renderer.h` | The GPU resource owner and its initialize/render/resize interface. |
| `src/renderer/renderer.cpp` | Device/swap-chain lifecycle, frame recording, depth/back buffers, resize, and fence synchronization. |
| `src/renderer/renderer_resources.cpp` | Mesh uploads, post-process descriptors, and mapped constant-buffer allocation. |
| `src/renderer/renderer_constants.cpp` | Conversion of scene data into shader constants and writes into the available frame's buffers. |
| `src/renderer/renderer_pipeline.cpp` | Root signature, static samplers, input layout, and pipeline states. |
| `src/renderer/gpu_types.h`, `dx12_helpers.*` | GPU layouts, per-frame resources, and small DirectX helpers. |
| `shaders/scene.hlsl` | Vertex and pixel shader source. CMake embeds it in a generated header; the existing runtime shader compiler still compiles it during initialization. |
| `tests/` | CPU regression checks and an optional hidden-window GPU smoke test. |

The application polls input and calls `renderer.render(poll_input())`. The renderer waits until its current frame's GPU work is finished, updates its CPU scene, converts scene values into frame/draw constants, binds resources, draws, and signals the fence. `FrameResources` still owns both constant buffers and its command allocator; the extraction preserves their shared reuse boundary.

Historical refactor example (the active renderer now loads the GLB instead):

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

The preparation preserved the inherited cube/pyramid demo and controls. That baseline was a fixed two-object scene with frame-based animation/movement, 16-bit indices, and one checker texture; the GLB utility below replaces its active geometry and removes its demo animation. The pre-course utility fix constrains border/corner resizing to a 16:9 client area, fits maximize to that ratio, and corrects the projection for the actual viewport aspect ratio. The new course uses imported geometry. The minimal draw list now follows the imported mesh-part count; there is no general engine framework or asset manager.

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

The optional GPU test requires a working DirectX 12 adapter. It initializes the renderer in a hidden window, compiles shaders, draws multiple frames with culling/desaturation changes, tests minimize/restore and resize, and checks for debug-layer errors when the layer is available:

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
| R | Reset to the initial framing of the imported scene |
| C | Toggle back-face culling |
| G | Toggle fullscreen desaturation (currently starts disabled) |

The imported scene uses authored material base colors and the inherited directional lighting, without mesh texture sampling. T/M/F were specific to the retired procedural demo. The editor will be introduced in later blocks.

## Static GLB import utility

The active asset is `assets/scenes/ObjectsSet1.glb`. Every application/test build stages it at `assets/scenes/ObjectsSet1.glb` beside the executables. Runtime resolution uses the executable directory, so Rider and terminal working directories do not affect loading. Re-export the source GLB, build, and restart to use a changed scene; live reload and scene switching are not implemented.

`src/assets/gltf_import.cpp` uses vendored [cgltf 1.15](https://github.com/jkuhlmann/cgltf/tree/v1.15) (MIT; `third_party/cgltf/`). It reads the selected scene and converts each mesh primitive into our CPU `MeshData`, baking ancestor/node transforms into positions and inverse-transpose transforms into normalized normals. It negates Z to convert glTF's right-handed coordinates to the renderer's left-handed world and corrects index winding, including mirrored nodes. Each occurrence currently gets its own static mesh buffers; GPU sharing/instancing is not implemented.

Supported: embedded uncompressed GLB, static triangles, dense float positions/normals, optional float UVs, and unsigned 8/16/32-bit source indices whose values fit the current 16-bit mesh path (at most 65536 vertices per primitive). Non-indexed triangles also work. Each primitive's material `pbrMetallicRoughness.baseColorFactor` is copied as linear RGBA into `ImportedMesh::base_color`, then into `SceneObject::color_tint`; missing material/color data defaults to white. Factors must be finite and within [0, 1]. White vertex color preserves the tint in the existing non-PBR shader, which multiplies it by lighting without sampling a mesh texture. Textures, other material properties (including alpha modes and double-sided flags), lights, cameras, and vertex colors from the file are not imported. Sparse accessors, compression, required extensions, skinning, animation, morph targets, singular transforms, and oversized meshes are rejected with a file-specific error. The current file-size limit is 256 MiB.

`Renderer::create_scene_mesh_resources` uploads the decoded arrays using the existing upload buffers, copy commands, barriers, and fence wait. The procedural meshes no longer appear in the active scene. Mesh and draw vectors replace the fixed two-object arrays, and each buffered frame has a constant-buffer slot per imported draw, allocated at startup. `Scene::set_imported_geometry` sets static identity draw transforms (placement is already baked) and computes initial camera framing from bounds. The yaw-only camera remains. Conventional near/far depth mapping and explicit vertical field of view are implemented. Startup/reset framing uses a fixed 60-degree reference, independent of the adjustable rendering FOV; changing vertical_fov_degrees_ changes the lens without relocating the camera. Movement/timing remains rendering work.

## Current handoff

- **FOV behavior fix (2026-11-17, requested utility):** decoupled startup/reset camera placement from Scene::vertical_fov_degrees_. Scene::set_imported_geometry now uses a fixed 60-degree framing reference; Scene::update alone uses the adjustable FOV for rendering. Changing FOV and restarting at the same viewport size now preserves the camera pose: wider FOV reveals more with smaller objects, narrower FOV magnifies. R restores the same saved pose. The default remains 60 degrees. No new fit-scene control or lesson was added; 1.4a.2 stays complete and 1.4b remains unstarted. UTF-8 debug-directx build and all four suites passed, including runtime shader compilation/GPU smoke/debug-layer validation (out/build/debug-directx/Testing/Temporary/LastTest.log). No post-fix visual comparison performed.
- **Texture cleanup (2026-11-16, requested utility):** removed the legacy `checker_texture` sampling path, its 1x1 white fallback resource/upload, mesh samplers, and unused per-draw UV/sampler settings. Mesh shading now multiplies vertex color, authored tint, and existing lighting. UVs remain in imported mesh data. The fullscreen desaturation texture/sampler remain, with its SRV in the sole heap slot. UTF-8 debug-directx build and all four test suites passed, including runtime shader compilation and GPU debug-layer validation (`out/build/debug-directx/Testing/Temporary/LastTest.log`). No visual comparison was performed; appearance is expected to be unchanged because the removed sample was white. This utility did not advance the 4.S1 exercise/question recorded below.
- **State (2026-11-17):** **1.4a.2 - Field of view and matching initial framing is complete**: practical work passed and 1/1 conceptual questions passed. 1.4a.1 is also complete. No active assignment or question. Next proposed block: **1.4b - Frame-rate-independent camera movement**, not started; wait for explicit advancement. Skybox stays in milestone 4. Keep chat brief where possible while preserving teaching context; assistant handles test-only maintenance.
- **1.4a.2 explanation/preparation (lesson implementation, superseded by the FOV behavior fix above):** Before this block, Scene projection_scale_ was 2.15 while framing assumed 1.15. Replaced that mismatch with one Scene vertical_fov_degrees_ setting (60.0f) that supplies a derived scale to both existing paths. Assistant added `projection_scale_from_vertical_fov(float vertical_fov_degrees)` in src/math/transforms.h/.cpp: radians = degrees * pi/180, scale = 1/tan(radians/2), using C++20 std::numbers::pi_v<float> and std::tan from cmath. Input precondition finite 0<FOV<180; no runtime validation assigned. Full vertical FOV spans bottom-to-top view rays. At fixed camera pose, wider FOV reduces scale and object size while showing more surroundings. Matrix already uses horizontal scale s/aspect and vertical scale s, preserving proportions; widening viewport at fixed height and vertical FOV shows more horizontally. Near/far and W rows stay unchanged. CameraFrame continues carrying derived projection_scale; no shader or GPU layout change needed. Flow: Scene FOV -> helper -> Scene::update CameraFrame -> existing projection/view constants -> vertex shader; same FOV -> helper -> initial/reset camera placement at import.
- **1.4a.2 practical work (passed):** learner introduced Scene::vertical_fov_degrees_=60.0f and uses projection_scale_from_vertical_fov in both Scene::update and Scene::set_imported_geometry. Both former 1.15f framing factors now use the derived scale; margin 1.25f and reset/guard behavior are retained. CameraFrame carries the computed scale, preserving existing near/far and shader flow. Old projection_scale_ remains only as a commented-out line; no functional issue. No production correction was required or made by the assistant. Assistant updated the expected scene scale and added FOV/initial-framing checks. Learner did not supply the optional framing prediction; no inference of conceptual mastery from that omission.
- **1.4a.2 acceptance/verification (complete):** practical passed; **1/1 questions passed**. Final follow-up: "Now narrow the viewport while keeping its height, vertical FOV, and camera position fixed. A centered cube remains fully visible. What happens to its pixel height and shape, and to the amount of scene visible on either side?" Learner correctly answered that pixel height and shape stay the same and visible scene on either side decreases. This resolves the earlier prediction that widening the viewport makes the cube shorter. No active question or unresolved feedback. UTF-8 debug-directx build and all four suites passed. CPU checks verify known 60/90-degree scales, narrower/wider fixed-pose lens behavior, existing aspect/depth regressions, and all eight imported scene-bounds corners fitting clip X/Y/Z at 16:9 and tall 4:9 initial framing. GPU smoke verifies runtime shader compilation, draws, post-process, and resize; debug-layer validation passed. Evidence: out/build/debug-directx/Testing/Temporary/LastTest.log. No visual inspection or learner visual report. Initial framing recalculates on import/startup; R restores the saved position. Post-completion user screenshots at 160 and 60 degrees exposed the startup camera compensation; the requested utility fix above decouples it. Rider logs confirmed debug-directx builds and Build Before Run, so the prior old-executable warning was unsupported. Completion recorded; wait for explicit advancement.
- **1.4a.1 explanation:** Before this block, `make_projection_matrix` in `src/math/transforms.cpp` had depth row `{0, 0, frame.depth_bias, frame.depth_scale}` and last row `{0, 0, 1, 0}`. The old scene values produced clip z = 0.25*z - 0.10 and clip w = view z, hence normalized depth = 0.25 - 0.10/z (effective near 0.4, no finite far plane). For our +Z-forward, column-vector convention, replace those coefficients with A = f/(f-n), B = -n*f/(f-n), so normalized depth A+B/z maps near n to 0 and far f to 1. GPU clips against 0 <= clip z <= clip w, then performs perspective divide; do not divide in the vertex shader. Require finite parameters with 0 < n < f. Near/far are camera-space forward distances, not radial distances; changing them clips geometry and remaps depth without changing apparent size. Existing depth clear 1 and LESS comparison fit this mapping. Flow: Scene::update -> CameraFrame -> make_projection_matrix -> Renderer::make_frame_shader_constants (projection * view) -> scene vertex shader -> GPU clipping/depth.
- **1.4a.1 practical work (passed):** learner replaced CameraFrame depth coefficients with near_plane/far_plane, correctly computed `A = far/(far-near)` and `B = -A*near` in make_projection_matrix, and placed them in the depth row while preserving X/Y/W rows. Learner moved scene settings into members in scene.h (near 0.1f, far 100.0f, projection_scale 2.15f) and feeds them through Scene::update. No production corrections were needed or made by the assistant. Assistant updated the stale test initializer and added behavioral checks for near/far boundary mapping, clipping outside both planes, interior depth ordering, perspective W, and scene settings; original aspect/proportion checks remain. UTF-8 debug-directx build and all four suites passed, including runtime shader compilation, GPU draws/post-process/resize, and debug-layer validation. Evidence: out/build/debug-directx/Testing/Temporary/LastTest.log. No visual inspection or learner visual report; automated behavior evidence is separate. Runtime validation of invalid near/far inputs was not assigned.
- **1.4a.1 verification (complete):** practical work passed; **1/1 questions passed**. Final follow-up: "Return the near plane to 0.1. The cube initially spans camera-space z = 1 to z = 3. Now move the camera forward by 0.5 toward the stationary cube. How far ahead of the camera is the nearest face now, and is that face clipped by the near plane?" Learner correctly answered nearest face is 0.5 ahead and is not near-clipped because 0.5 > 0.1, resolving the camera-to-object versus camera-to-near-plane confusion. Earlier response correctly identified near-face removal and partial side-face clipping; assistant corrected retained depth to half (z=2..3), not one third. Formula derivation remains self-reported as blurry and unverified; memorization was not required for this block. No unresolved conceptual check or active assignment; completion recorded and stopped.
- **Course status:** 1.1a's sole question was explicitly skipped with the import teaching work (0/1 answered, not passed); exact former question: "Why would copying the Cube's raw position bytes into our existing vertex buffer fail, even though those bytes contain valid floats?" No answer/misunderstanding was recorded. 1.1b decoding and 1.1c upload/display were handled by the assistant as utility work, not learner exercises. Import/layout/upload understanding remains unverified; do not resume that quiz automatically. Current skybox verification is recorded separately below.
- **Skybox small-block plan (milestone 4, original roadmap position):** 4.S1 viewing direction versus camera position; 4.S2 a dedicated fullscreen sky draw with a simple visible gradient; 4.S3 derive world viewing directions from screen position and camera rotation; 4.S4 prepare/upload a six-face cubemap; 4.S5 bind/sample it using those directions. Split further if API setup becomes too large. Reuse existing fullscreen machinery; sky is a renderer background, not another procedural scene object. Other milestone 4 features remain deferred.
- **4.S1 explanation/implementation:** inspected `Renderer::render` in `src/renderer/renderer.cpp`: `constexpr float clear_color[] = {0.0f, 0.25f, 0.85f, 1.0f};` then `ClearRenderTargetView` fills the background uniformly before opaque draws. A skybox instead supplies a color for each world viewing direction, modeling an infinitely distant environment. Turning changes the direction associated with a screen pixel; translating with orientation/projection fixed does not. Expected later result: sky details move across the screen on rotation but show no translation parallax. Existing fullscreen geometry in `shaders/fullScreenVS.hlsl` can cover the screen without a cube mesh. No renderer/shader changes in this explanation-only block.
- **4.S1 practical work:** not assigned (explanation only). Normal case: turn camera toward another sky direction. Diagnostic case: translate sideways without turning; sky features must not slide like nearby geometry. No build, shader compilation, or runtime observation was performed for this block; earlier validation below describes earlier work only.
- **4.S1 verification:** **0/1 passed; deferred at the user's request on 2026-11-16, unverified.** Exact saved **Question 1/1:** "You strafe the camera to the right without turning it. A distant cloud in the skybox slides left across the screen, just like the nearby cube. What is wrong with the skybox's camera handling, and what should the cloud do instead?" No answer or misunderstanding recorded. Resume this saved verification when the skybox portion of milestone 4 is reached in normal roadmap order, unless the user explicitly changes that order. Deferral is not a pass.
- **Milestone 1 plan/status:** 1.1 first mesh import, 1.2 imported placement, 1.3 authored composition, 1.4 inspection workflow. The utility supplies static geometry/placement/composition through baked transforms and a minimal draw list. These implementation results are not passed 1.2/1.3 lessons. Initial framing is provided; 1.4's near/far mapping and field of view/framing are implemented; camera movement/timing remains incomplete. Reload is deferred until needed in milestone 4. Do not turn the import utility into a new series of parsing lessons.
- **Asset:** `assets/scenes/ObjectsSet1.glb`, 136004 bytes; Cube, Cube_tall, Icosphere, Plane. Vertex/index counts: 24/36, 24/36, 3840/3840, 4/6. Positions/normals/UVs and unsigned 16-bit indices; no extensions or authored node transforms in this export. Position arrays already contain the authored placement. Source file was preserved; staged copy SHA-256 matches `379620599b8191681a2aebdb7e6ccd9b658476dccb20e1f380db0ace7728622e`.
- **Essential flow:** `load_glb_scene(path)` -> owned CPU mesh arrays -> `upload_mesh_geometry(mesh.geometry)` -> static `scene_meshes_` and `draw_items_` -> existing `Renderer::render` indexed draw loop. Import is CPU-only and occurs at startup. GPU uploads reuse the existing lifetime/synchronization boundary. Material base colors now feed the existing draw tint; no extra scene or scene-switching system was introduced.
- **Color side quest (complete, 2026-11-13):** imported per-primitive base-color factors in `gltf_import.cpp/.h`; `Scene::set_imported_geometry(const ImportedScene&, float)` copies them into each draw's tint. Existing `update_draw_constants` and `scene.hlsl` multiply that tint with the white fallback and inherited lighting. The supplied GLB yields a blue cube, green sphere, orange plane, and white tall cube (no assigned material). Source asset and shaders are unchanged. No formal material block is passed/skipped/renumbered, and no quiz or exercise was assigned. Full material support and accurate display conversion remain roadmap work, so this does not promise an exact Blender viewport match.
- **Color validation:** UTF-8 debug-directx build and all four suites passed, including runtime shader compilation/GPU smoke. Existing CPU scene checks now verify all four authored/fallback RGBA values reach draw tints. Log: `out/colors-check.log`. Computer-use screenshot of the rebuilt executable confirmed the blue cube, green sphere, orange/brown lit plane, and neutral tall cube; the instance was left open for the user. Release/ASan were not rerun. Learner understanding is unverified.
- **Current validation:** UTF-8 clean debug-directx build passed, then the final incremental build correctly recompiled consumers of changed scene/input headers. Four suites pass: renderer_core (real asset counts, coordinate/winding/normal checks, dynamic draw mapping, static placement, camera reset and toggle behavior); gltf_import (truncated file, missing normals, bad index/byte range, singular/mirrored/nonuniform transforms and parent transforms using temporary copies); window_resize; renderer_gpu_smoke (both frame slots, culling, desaturation/bypass, minimize/restore/resize). Runtime shader compilation and GPU debug-layer validation passed. Logs: `out/import-build.log`, `out/import-final-check.log`, `out/build/debug-directx/Testing/Temporary/LastTest.log`. Release/ASan were not rerun; ASan's missing-runtime limitation remains.
- **Visual evidence:** computer-use screenshot of the debug-directx executable showed both cubes, the sphere, and the plane with neutral shading, culling enabled, and the initial camera framing. The check instance was closed afterward. An injected G key did not visibly change the image, so interactive keyboard-toggle verification is inconclusive; CPU/GPU smoke tests verify the explicit toggle input path. No screenshot claim is made for the final error-validation-only rebuild.
- **Rendering focus:** 1.4a.1 and 1.4a.2 are complete. Next proposed block is **1.4b - Frame-rate-independent camera movement**; no preparation, assignment, or quiz started. Wait for explicit advancement. Continue materials and lighting after the inspection workflow; skybox stays in milestone 4.
- **Earlier work:** preparation refactor and fixed-aspect resizing were utilities, not lessons; resize quiz withdrawn (0/2, not passed). Abandoned extra-cube lesson was removed and is not progress. Prior rendering track through texture filtering is complete; reuse it without restarting a C++ course. Ninja's localized include-prefix issue was repaired using matching UTF-8 configure/build settings on 2026-11-10; keep those settings consistent.
- **Desaturation:** completed side quest, unrelated to formal milestone completion. G selects offscreen scene -> fullscreen effect -> back buffer or direct-to-back-buffer bypass; initially disabled. Frame-safe transitions, resize SRV refresh, and existing effect code are retained. Former F.1 question remains withdrawn. It does not pass, skip, or renumber milestone 5.
