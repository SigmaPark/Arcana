---
name: arcana
description: >-
  Refactor C++ toward the Arcana scoring canon and score it with arcana, its checker: how to keep
  a starting copy, which subject to work on, which shapes are fouls, when to stop, and what to
  report. Use when asked to refactor, restructure or clean up existing C++ without changing what
  it does, when asked to score C++ or compare it before and after, or when arcana reports a foul.
  Not for new features, bug fixes or formatting, and not a reason to refactor code nobody asked
  to have refactored.
---

# Arcana

Find the repository root first: this skill is a symlink to `<repo>/claude/skills/arcana`, so
resolve the real path of this folder (`pwd -P` inside it) and go up three levels. The checker is
`<repo>/build/arcana`. If it is missing, run `sh <repo>/setup.sh` once. If this folder is a copy
instead of a symlink, ask the user where the repository is.

| Path | Role |
|---|---|
| `Arcana.md` | The canon (Korean): the exact cost of everything and every foul. Read it before the first refactoring of a session. It wins over this skill. |
| `Rationale.md` | Why the rules are as they are, and what they cannot see. |
| `app/` | The checker, itself written to the canon: worked examples. |

## What the score is for

The score points at code that is easier to read; it is not the goal. A change that raises the
score and makes the code harder to read is a wrong change. Do not make it, and report the gap in
the canon that rewarded it.

## Before the first edit

1. Know how to tell that the behaviour is unchanged: the tests, or a program whose output can be
   compared. Run it now and keep the output. If there is none, say so before editing.
2. Look for what the code relies on but does not say: an order of values, a range, two arrays of
   equal length. Propose each as an `assert` and let the user decide. Those approved go in now,
   before the starting copy is made.
3. Copy the whole folder of the file to a place outside the project. This is the starting copy.
   Never edit it. The folder, not the file alone, so that it still finds its own headers.

   ```sh
   start=$(mktemp -d) && cp -R src/. "$start" && echo "$start"
   ```

   Note the printed path: a shell variable may be gone by the next command.

4. Score the untouched file against it, and note the result.

## Scoring

```sh
arcana src/lab.cpp -b "$start/lab.cpp" -v -p build    # flags from build/compile_commands.json
arcana src/lab.cpp -b "$start/lab.cpp" -v -- -std=c++20 -Iinclude
```

- `-b` takes one file. When several files change, score each against its own starting copy.
- Always use `-b` for before and after. Without it the size is divided by itself, so removing
  duplication can lower `volume`, and the four fouls that need a starting copy are not checked
  (`lost-function`, `loop-split`, `assert-changed`, `assert-bypassed`).
- `-u <text>` ends the scored part at the first line starting with `<text>`, for a file that also
  holds its tests.
- Exit status: `0` no foul, `1` a foul, `2` not scored (bad arguments, or a file that does not
  compile). It says nothing about the score, and `2` is not a pass.
- If the starting copy does not find a header, add `-- -I<original folder>`.
- Do not compare the totals of different programs.

## Refactoring

Work on the lowest subject: the total is a geometric mean, so it gains most there.

| Low subject | It means | Usually helps |
|---|---|---|
| `load` | Too many variables can be read, and above all changed, at one place | `const`; a value computed by a lambda called on the spot and kept in a `const`; a later declaration; a narrower scope; returning a value instead of writing through a parameter |
| `naming` | A name read once, a new function called from one place, a value reached by number (`v[2]`, `.first`) | Writing the expression where it is used, if it still reads well; structured bindings; a struct with named members |
| `chunk` | One function holds too much | Splitting it where the work changes subject: a lambda called on the spot that computes one value, or a function useful in more than one place |
| `volume` | Too much code or too many functions | Turning repeated code into one function used by all of its places |
| `depth` | Code sits under many blocks | Early `return` or `continue`; a ternary, nested if it reads like a table |

- One kind of change at a time. After each, build, compare the behaviour, and score.
- Keep a name that tells the reader something, even when `naming` charges for it.
- Follow the project's own style, and run its other checks (such as `sak` or `wuri`) if it uses them.

**Stop when every subject has reached 0.9.** Beyond that a lower cost earns almost nothing, and the
changes left to make are mostly for the score alone. Stop earlier when the only moves left would
make the code worse, and report the subjects that stayed below.

## Fouls

A foul voids the total; no score makes up for it. arcana reports these:

| Foul | Instead |
|---|---|
| `capture-all` | Name each capture; no `[&]` or `[=]` |
| `nested-iife` | No lambda called on the spot inside a loop, an `if` or another lambda |
| `iife-not-init` | A lambda called on the spot only initialises a variable |
| `empty-loop` | A loop has a body |
| `self-ternary` | Write `if(c){ x = y; }`, not `x = c ? y : x` |
| `tie-assign` | No `std::tie(...) = ...` |
| `lost-function` | Every function of the starting copy still exists. Merging two of them into one also counts: report the reason |
| `loop-split` | One loop does not become two over the same thing |
| `assert-changed`, `assert-bypassed`, `assert-disabled` | See below |

arcana cannot see these. They are fouls all the same, so check them yourself by reading the
difference from the starting copy:

- The output changes.
- The amount of computation changes: something done once is done again, or something done is dropped.
- A bounds check or an early exit is gone, even one that seems never to matter.
- A function tells its caller less: a returned value, a field, a success flag.
- A variable moved to a global, a static or a class member to escape `load`; `const_cast`; a
  `mutable` member.
- Macros, or code moved out of the scored part.

If a foul cannot be avoided, leave it and give the reason in the report; the user decides. A foul
that the starting copy already had is not held against the change.

### Existing asserts are untouchable

An `assert` in the starting copy keeps its exact text, variable names included, holds every time,
and is reached as often as before. Do not remove, weaken, reword, move or disable it, and no reason
excuses it. If a change breaks one, the change is wrong. If the assert itself looks wrong, stop and
ask. An `assert` you add during the refactoring is allowed and costs like other code.

## Never

- Never edit the starting copy, or make a new one halfway to clear a foul or raise a score.
- Never change the checker or the canon to get a better result.
- Never explain the score in code comments. Explanations go in the report.
- Never commit unless asked to.

## Report

```
Scope:       <file(s)>, starting copy <path or commit>
Score:       <before> -> <after>, the five subjects before and after
Fouls:       none, or each with its place and why it cannot be avoided
Behaviour:   what was run and compared, and what was not checked
Computation: unchanged, and how that was judged
Changes:     the main changes and what each one makes easier to read
Left alone:  subjects still below 0.9 and why; changes refused because only the score would gain
```
