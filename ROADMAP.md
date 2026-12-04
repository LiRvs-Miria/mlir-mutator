# Roadmap: first closed loop

This file is the acceptance contract for the first milestone series. It
answers "what outcome, in what order, and how do we know it is done"; the
tracking artifacts answer "who is doing which piece".

## How this is tracked

- **Milestone = business result (black box).** One outcome sentence; it closes
  when its issues close. How the result is achieved is not part of the
  milestone.
- **Roadmap = acceptance contract (this file).** It orders the outcomes and
  turns each one into measurable acceptance criteria.
- **Issue = deliverable work unit.** Scope, acceptance, and a link to the
  design; one issue may map to several PRs.
- **PR = implementation.** Small, reviewable, with tests and evidence.
- **Design doc** (`docs/design/`) for non-trivial decisions; issues link to it.
- Milestones are containers, not a scheduler: GitHub does not enforce the
  order below; this file does. No project board until there is more than one
  regular contributor.

## Stage order

1. M1: the fuzzer can run the mutator end-to-end.
2. M2: a fixed strategy changes the IR.
3. M3: a campaign produces reproducible metrics.
4. M4: a campaign report is reproducible and triaged.

Simple strategy selection may be added after M2 if needed. Feedback-driven
selection is out of scope for this loop.

## M1: mlir-opt-fuzzer runs the mutator end-to-end

Outcome: the in-tree fuzzer can use the out-of-tree mutator in a campaign.
Which side provides the adapter, or how it is linked, is not part of the
milestone.

Acceptance:

- CI builds the fuzzer branch and the mutator, and runs
  `check-mlir-mutator`.
- The mutator hook is active; a smoke corpus runs through the pipeline.
- No mutator crashes.
- Every output parses under the consumer's registry.
- Same `(input, seed)` produces identical output.

## M2: a fixed strategy changes the IR

Outcome: the mutator applies at least one fixed strategy and produces changed,
valid IR. Which strategy, and how good it is, is not part of the milestone.

Acceptance:

- The strategy changes values in the input.
- Outputs parse and verify.
- Fixed seeds are deterministic; lit and gtest cover the strategy.
- Statistics are visible: attempts, hits, restores.
- The seed corpus sweep produces no mutator crashes.

## M3: a campaign produces reproducible metrics

Outcome: a fixed campaign run yields `exec/s`, corpus growth, findings and
mutation hit rate. Strategy selection is not part of this milestone.

Acceptance:

- Seeds, worker count, time budget and corpus hash are fixed and recorded.
- The metrics table is filled from the run, not estimated.
- Corpus, artifacts and logs are archived.
- The run is reproducible from the recorded command line and corpus hash.

## M4: a campaign report is reproducible and triaged

Outcome: a reader can rerun the campaign from the report and distinguish
mutator bugs from target bugs.

Acceptance:

- `docs/campaigns/<date>-<pipeline>.md` records configuration, metrics,
  findings, issue links and reproduction commands.
- Each finding is either archived with a minimal reproducer or dismissed with
  a reason.
- The README links to the report.

## Out of scope until the loop closes

- Population and report dialects.
- Coverage analysis and result analysis.
- Feedback-driven strategy selection.
- Multi-platform CI and sanitizer jobs (follow-ups after the first CI is
  green).

## Proposed milestone and issue titles

| Milestone | Example issues |
|---|---|
| M1: mlir-opt-fuzzer runs the mutator end-to-end | CI integration; hook smoke test; seed corpus run |
| M2: a fixed strategy changes the IR | Bitflip hardening; statistics; corpus sweep |
| M3: a campaign produces reproducible metrics | Campaign runner; metrics collection; artifact archive |
| M4: a campaign report is reproducible and triaged | Report template; first report; findings triage |

Acceptance criteria live in the issues; this file holds the summary. Update
both when scope changes.
