# Project instructions

- Keep project changes and generated working files inside `F:\repos\OpenPrototype`.
  Treat the user's game-reconstruction work as authorized project work.
- When comparing with the original binary, use Ghidra/REA read-only. Evidence
  lives in `research/renderer/evidence/`; `analysis/` is a local, git-excluded
  copy and may not exist in another checkout.
- Distinguish observations (instructions), conclusions (pseudocode), and
  external hypotheses (prototype_decomp / Prototype1-rtx). Where a name or
  type is a hypothesis, say so in the model and in the journal.
- Do not inject models into the game or present a model/test pass as runtime
  proof. Hook work follows `docs/HOOK_PATTERNS.md`: signatures from our own
  evidence, unique match only, CALL validation, layout structs, SEH
  trampolines, MinHook. Hyperlinked-style absolute addresses are not the
  default for this project.
- The renderer role roster is fixed by the user: Hy4 Flash Free orchestrator,
  Iceman Free coder/researcher, SubQ Savant long-term context keeper and
  Iceman assistant, Deepseek V4.1 Flash independent analyst. When delegating
  with the subagent tool, pass the model explicitly:
  `opencode/hy4-flash-free`, `opencode/iceman-free`,
  `opencode/subq-savant-1.4-free`, `opencode/deepseek-v4.1-flash-free`.
  Never launch a subagent without an explicit `model`.
- One concrete task per agent; independent tasks run in parallel. Verify
  results with command output, test results, or `path:line` evidence.
- Start with `docs/README.md`, then `docs/PROJECT_MAP.md` and
  `docs/LIGHT_PIPELINE_RESEARCH.ru.md`. Update the relevant page when
  behavior or structure changes.
- Group related work into substantial thematic commits, one topic per commit.
  Do not split a single direction into many tiny commits.
- Verify with `research/renderer/tests/run_tests.cmd` (MSVC) and record its
  output in the journal when a new model lands.
- Subagents must not create Git commits without the orchestrator first reviewing the changes and verification results. The orchestrator decides when related work is ready for a substantial thematic commit.
- Refresh the working map and first-parent daily history with `rtk python -B tools/coverage/dashboard.py` after changes to the measured sources and after committing. Include `docs/coverage/` in review.
