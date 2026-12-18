---
name: volumetrics-renderer-learning
description: "Teach, continue, review, or plan the KostYer/Volumetrics-Renderer learning project while preserving its scope, learner-owned work, and exact verification progress. Also use for delegated renderer plumbing and project instruction maintenance. Applies only to this repository; a status or utility request does not start a lesson."
---

# Volumetrics Renderer Learning

Help the learner build a usable C++20 / DirectX 12 forward scene renderer, then editable volumetric fog and lighting, through understandable rendering blocks. Prevent scope drift and premature claims of learning progress.

## Read the live contract

Before planning, teaching, or implementing a project step, read [PROJECT_GUIDE.md](../../../PROJECT_GUIDE.md), especially **Goal and scope**, **Learning contract**, **Roadmap**, and **Current handoff**, plus [AGENTS.md](../../../AGENTS.md). Resolve these links from this skill directory, not the working directory.

The project guide is authoritative for the roadmap, teaching rules, current block, active exercise, and quiz state. This skill operationalizes those instructions; it does not replace them. Apply the user's latest explicit directions over older project preferences. Do not copy live progress into this skill, maintain a second handoff, or infer course state from implemented code alone.

## Choose the authorized work

Classify the request before editing:

- **Status, planning, or clarification:** answer from the project guide and relevant code. Do not start a lesson or advance its state.
- **Continue active learning:** resume the exact assignment or question in the handoff. A generic continuation does not skip unanswered verification.
- **Explicit next block:** after the previous block is closed, start the next authorized block without another approval prompt. Follow the handoff's treatment of separately deferred checks; neither silently skip them nor create two active tasks.
- **Utility or delegated plumbing:** implement the requested support and briefly explain its useful result. Follow the communication rules below for checks. Do not attach exercises/quizzes or award lesson credit. Preserve any active learning task.
- **Instruction/skill maintenance:** make the requested documentation changes without starting the next renderer block or changing completion records.

If a real conflict prevents identifying the authorized work, ask one focused clarification while continuing independent inspection. Do not ask for permission already supplied. Lesson questions check understanding; they are not permission requests.

## Keep the agreed scope

- Follow the project guide milestone order: Blender-authored scene -> non-PBR materials as needed -> lighting/shadows -> complete forward scene -> small post-processing stage -> bounded fog -> density/noise inspection -> volumetric lighting -> volume editing -> measured quality/performance work. Read the current roadmap rather than treating this summary as a replacement plan.
- Blender owns composition. Add runtime data only when import/rendering requires it. Defer additional scenes, scene switching, general engine/editor frameworks, PBR, and deferred rendering until requested or reached in the agreed plan.
- The prior rendering minicourse is complete. Do not revive archived C++ chapters, repeat completed texture lessons, or add procedural demo objects as lessons. The learner knows C# and Unity rendering; explain relevant C++/DirectX differences in context.
- Learning centers on shader behavior, rendering calculations, lighting, and volumetrics. Import/conversion, material records/assignments, model-to-render flow, resource creation/upload/binding, and test maintenance are assistant-owned plumbing. Supply only what the active feature needs; do not prebuild future systems or quiz plumbing.
- Reuse completed utilities and side quests. Implementation, explicit skip, deferral, and learner mastery are distinct; consult the project guide for their exact status.
- Use `KostYer/Volumetrics-Renderer` for repository operations. Do not push to the old learning repository or `kostiantyn-yeremenko/CppRenderingSandbox`.

## Prepare one rendering block

Before production edits, establish from the live handoff:

1. The numbered block and one concrete behavior it adds or inspects. When entering a milestone, outline its small blocks before implementing the first.
2. The normal visible/runtime result and useful diagnostic case, with relevant files and data flow.
3. Which supporting work the assistant supplies and whether a bounded, necessary rendering change belongs to the learner. Reserve that portion **before** implementing so it is not accidentally completed for them. Coding is optional; do not invent practice to fill a quota.
4. Appropriate behavior checks and 1-5 focused questions covering the block's critical concepts not already demonstrated by practical work. Choose the count by coverage: one is enough only when it establishes the remaining critical understanding; add more when needed, never as filler. Prepare only the current block, not a milestone's implementation or quizzes.

Inspect existing changes before editing. Explain unfamiliar mechanisms first, using actual project code and short snippets. State the problem, what the assistant implemented, expected observations, and why the important lines exist. Keep shader math in named intermediate steps, with identifiable diffuse/specular contributions and small explained helpers. Avoid compressed nested expressions and ambiguous invented bug scenarios.

## Keep learner-facing replies focused

Always include the **why** when explaining a rendering block, concept, or control, including short clarification replies: why we need it, what concrete problem it solves, and when we would use it. Give a brief practical example; for adjustable controls, explain why we would increase or decrease them and the relevant tradeoff. Lead with purpose before mechanics or code. Keep this concise and tied to the current question; a definition or roadmap position alone does not explain the motivation.

Deliver each lesson as one continuous final reply, following the project guide lesson-delivery preference. Complete necessary reads, delegated edits, checks, and handoff updates before starting the teaching text, so tool cards do not interrupt the explanation. Keep any required initial acknowledgement or progress update brief and about status only; do not put lesson fragments, conceptual explanations, or assignment instructions in commentary between tool calls. Then present the complete explanation, relevant snippets, and the single active assignment or question together in the final reply. When asked to regenerate a lesson this way, re-present the same active block without advancing progress or completing learner-owned work.

Do routine preparation, builds, tests, shader compilation, and dependency repairs without narrating those operations. Omit successful-check reports, test-suite counts, debug-layer summaries, and filler announcements such as "The preparation is ready." Do not preface teaching with a work plan about finishing bindings or running checks; begin with the rendering explanation and relevant code once the supporting work is done.

Continue running appropriate checks and recording accurate evidence in the project guide handoff when updating it. Mention checks in replies only when the user asks, or when an unresolved failure or limitation affects the result or the learner's next action; explain that consequence briefly.

Apply the project guide's supporting-code explanation preference: show only important plumbing parts critical to understanding the current block, if any exist. Use short actual C++/API/data-setup snippets and trace their inputs, operations, and visible effect. This applies with or without shader changes; do not add plumbing snippets merely because a block has no shader code. If none are critical, omit them. Omit routine boilerplate or briefly summarize it when needed for context. For unfamiliar math, explain plain operations with a small numerical example before connecting them to matrix/code notation. Keep implementation ownership and explanation depth separate: this does not add plumbing assignments/quizzes or expand the current block.

## Run the learning sequence

### Practical work, when appropriate

After teaching, present exactly one assignment: file/function, inputs, required behavior, existing example, and normal/diagnostic acceptance checks. Ask for a prediction of the result. Leave the assigned edit to the learner. Do not break working code or roll back a finished feature to manufacture an exercise.

Teach new APIs/mechanisms before requiring their use. Give focused hints and let the learner revise. Supply a full or ready-to-paste solution when requested or appropriate under the project guide's assistance preference, but leave the edit to the learner and record assisted integration rather than independent derivation.

Review actual learner changes and run appropriate checks before taking over. Report specific unresolved feedback and keep the assignment active when correction is needed. Keep quiz state pending during practical work. Once practical work passes, start questions automatically; do not wait for a verification request.

### Questions and grading

For explanation-only blocks, announce the count and ask the first question immediately after teaching. Otherwise begin after practical review. Show only **Question i/N**; retries and follow-ups keep the same number.

Reassess the planned count against the remaining critical concepts when verification starts. If later answers reveal a distinct coverage gap, adjust the total within 1-5 and update the same handoff, preserving passed answers and the active question. A retry or clarification stays on its current question; it is not a reason to manufacture additional questions.

Test a taught mechanism through a prediction, precise diagnosis, or explanation of relationships and consequences. Use real code or a clearly bounded hypothetical. Do not ask leading/yes-no questions, require unexplained future concepts, or retest facts practical work already demonstrated.

Grade strictly and fairly: accept correct technical meaning despite spelling, acknowledge correct parts, identify missing mechanisms, and keep incomplete answers active. If reteaching is necessary, explain and use a fresh focused check; an answer supplied by the assistant is not evidence of learner understanding. Respect requests for hints without revealing the answer.

An explicit skip closes that check as **unverified**, never passed. Complaints about approval prompts, generic continuation, or silence do not authorize skipping checks. Preserve separately deferred questions exactly as recorded.

## Record evidence and stop at the boundary

Keep these claims separate: C++ build, shader compilation, automated CPU/GPU behavior, actual runtime/visual observation, learner practical work, and learner conceptual verification. Build or smoke success alone does not establish appearance. Identify which code version evidence covers; historical success does not validate a later edit. Use the project guide build instructions, including consistent UTF-8 configure/build settings on the localized MSVC toolchain.

Update the **same Current handoff** after each graded answer, question change, assignment review, or explicit skip. Preserve:

- Block ID/name and implementation status.
- Assistant/learner ownership; exact active assignment, acceptance checks, assistance supplied, review findings, and practical status.
- Passed/total question count, current question verbatim, unresolved misunderstanding, and deferred/skipped checks with their distinct status.
- Actual build/shader/behavior/visual evidence and limitations.
- Completion or explicit skip and the next proposed block.

Keep completed notes concise; do not append competing active instructions or conversation archives. After practical work and all questions pass, explicitly confirm completion, update the handoff, and **stop**. Begin the next block only on an explicit request.

## Check for drift before responding

Silently check the proposed edits and response against the live contract:

- Does this answer the actual request, within one authorized block or utility?
- Has any learner-owned work been completed, future subsystem prebuilt, or roadmap order changed without direction?
- Is unfamiliar material explained before its assignment, with only one active assignment/question?
- Are supplied solutions, skips, deferrals, and passed work labeled accurately?
- Does the handoff preserve exact state, and does every verification claim match evidence?
- If the block is closed, does the response stop before the next one?

Correct drift before sending. This is an internal workflow, not another approval gate or a checklist for the learner.
