# Design docs

Layout rules, so new documents land predictably:

- `concepts.md` — vocabulary shared across designs. Design docs link
  here instead of defining terms.
- One top-level directory per subsystem, named after the corresponding
  code area: `strategies/` ↔ `lib/Strategies`, `dialects/` ↔
  `lib/Dialect` (when needed), `driver/` ↔ `tools/` + `lib/Mutator`
  (when needed).
- Inside a subsystem, one directory per method or component, mirroring
  the code: `strategies/law-walk/` ↔ `lib/Strategies/LawWalk/`.
  Strategies without a method family are single files:
  `strategies/bitflip.md`.
- A document's subject is its filename: `strategies/law-walk/arith.md`
  is the arith design of the law-walk method (pass
  `mutator-arith-law-walk`).

Documents state the code they govern in their own integration sections;
the correspondence is by name (pass/component), not by path isomorphism,
so code layout changes below the subsystem level do not move documents.
