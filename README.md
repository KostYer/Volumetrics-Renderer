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

The retained application is `src/directx_sandbox.cpp`. It already contains:

- A Win32 window and DirectX 12 device, swap chain, command recording, presentation, and resize handling.
- Indexed cube and pyramid geometry, camera controls, depth testing, and a back-face culling toggle.
- Basic directional lighting, a procedural checker texture, and per-draw transforms/tints.
- UV tiling, WRAP/CLAMP addressing, and point/bilinear sampling controls.
- Per-frame command allocators and frame/draw constant buffers protected by fence values.

These are inherited mechanisms, not a finished scene renderer. Imported meshes/materials, a skybox, the full lighting system, offscreen/post-processing pipeline, volumes, and editor are still roadmap work.

The previous learning track is complete through texture filtering. Its long README and standalone C++/CPU-renderer exercises have been removed from the working project; the initial Git commit preserves them. The retained DirectX source was not refactored during this reset.

## Build and run

Requirements: Windows, a DirectX 12-capable adapter, Visual Studio C++ tools with the Windows SDK, CMake 3.25+, and Ninja. Use Rider's Visual Studio toolchain or an initialized Visual Studio developer shell.

```powershell
cmake --preset debug-directx
cmake --build --preset debug-directx --target directx_sandbox
.\out\build\debug-directx\directx_sandbox.exe
```

For the Visual Studio Build Tools installation used on this machine, an ordinary PowerShell can invoke the developer environment for a build:

```powershell
cmd /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && cmake --preset debug-directx && cmake --build --preset debug-directx --target directx_sandbox'
```

`debug`, `release`, and `debug-asan` presets remain available. The DirectX target is now enabled by default. Target name `directx_sandbox`, preset names, and `CPPRJ_` CMake option names are retained for build-configuration compatibility; the CMake project identity is `VolumetricsRenderer`. The old `rendering_sandbox` CPU target has been removed. Generated outputs stay under ignored `out/`.

On the currently selected MSVC installation, `debug-asan` compiles but cannot link because `clang_rt.asan_dynamic_runtime_thunk-x86_64.lib` is missing. That preset requires the matching Visual Studio C++ AddressSanitizer runtime component. The normal debug presets do not require it.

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

- **State:** project reset and roadmap established; no new renderer lesson has started.
- **Current block:** none. Milestone 1 is next when the learner explicitly asks to begin.
- **Completed baseline:** the previous texture-coordinate, address-mode, filtering, and frame-resource safety questions were passed. Do not restart those lessons automatically.
- **Changes in this reset:** fresh project README and agent guidance; removed legacy C++ exercises and the separate CPU-renderer demo; updated CMake source membership/project identity and applied the existing ASan option to the retained target.
- **Retained source:** `src/directx_sandbox.cpp` must remain byte-for-byte unchanged during this reset.
- **Verification:** `debug-directx` configure/build and `debug` configure/build pass for `directx_sandbox`; `git diff --check` passes. A SHA-256 comparison confirmed the retained source is byte-for-byte unchanged. `debug-asan` compiles but fails at link time because the selected MSVC installation lacks `clang_rt.asan_dynamic_runtime_thunk-x86_64.lib`. Release was not rechecked. Earlier shader compilation passed; no new visual check was performed, and T/M/F behavior remains independently unverified by the assistant.
- **Questions:** none active, no question count selected. The roadmap/setup task does not start a quiz.
- **Next action on request:** outline milestone 1's focused blocks, then prepare its first block and begin its 1-10 question verification after explaining it.
