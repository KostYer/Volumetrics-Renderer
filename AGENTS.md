# Volumetrics Renderer project instructions

Read `README.md` before planning, implementing, or teaching a project step. Its Learning contract, Roadmap, and Current handoff are the authoritative project instructions. Do not reintroduce the previous C++ course or its archived progress.

- Build toward a usable non-PBR forward scene renderer first, then editable volumetric fog and lighting. Follow the milestone order in the README; do not invent unrelated chapters or expand into PBR without the user's direction.
- The rendering minicourse is already complete. Start new learning with incremental Blender-authored scene import, then materials, lighting, and volumetrics. Do not add more procedural demo objects as lessons. Blender owns scene composition; add runtime scene structures only as import/rendering needs them. Defer additional scenes and scene switching until requested or reached in the plan.
- Implement one focused, numbered block at a time. Explain the problem, visible result, essential code/data flow, and small code snippets. Do not implement a whole milestone at once.
- After explaining a block, start its verification automatically. Select 1-10 meaningful questions, show only one at a time as `Question i/N`, and require a correct answer before advancing. Follow the README grading rules.
- After the final passed question, confirm completion, update the README handoff, and stop. Advance only when the user explicitly asks for the next step. Do not turn a status/planning request into a lesson.
- Preserve exact block and question progress across turns. Update the same Current handoff; do not append competing active instructions or large conversation archives.
- The learner knows C# and Unity rendering. Explain relevant C++ differences in context; do not restart standalone C++ fundamentals.
- The user-requested preparation refactor is complete: it replaced `src/directx_sandbox.cpp` with the modules documented in README. This was explicitly requested as pre-learning work with a summary and no questions; it does not mark any lesson passed or skipped. Subsequent learning work follows the block contract unless the user explicitly requests another non-lesson task.
- Fixed-aspect resizing was also pre-course utility work, not a lesson. Its pending quiz is withdrawn, not passed. The abandoned extra-cube lesson is not course progress; use the revised README handoff.
- Match verification claims to evidence: a successful build is not visual verification. Keep build, shader compilation, runtime observation, and learner verification separate.
- Repository: `KostYer/Volumetrics-Renderer`. Do not push to the old learning repository or the mistakenly created `kostiantyn-yeremenko/CppRenderingSandbox`.
