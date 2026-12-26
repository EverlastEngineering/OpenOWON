# Informal idea backlog

**An idea file in this folder is a thought, not a plan.**
Each file holds one idea that is worth keeping: something the meter could
do, a rough idea for a feature, a small annoyance worth remembering. The
idea has not been decided, sized or scheduled — it is here so it is not
lost.

The folder is a staging area, not a tracker. Its rules:

- **An idea file stays here until the idea becomes a GitHub issue.** The
  issue is the record from that point on: it carries the discussion, the
  labels and the decision.
- **When the issue is filed, the file is deleted** — the issue is the
  record, and the commit message says which issue it became, so the
  trail is complete.
- **An idea that is decided against** — rejected, merged into another
  idea, or simply not wanted — is **deleted** with the reason written in
  the commit message. Nothing is deleted without a word.
- **An idea that is picked up for real work** does not stay an idea: it
  becomes an issue, and from there it belongs in
  [the current defects folder](../current-defects/) if it is a bug, or in
  [the backlog](../backlog.md) if it is a planned feature.
- **The folder is never emptied on purpose.** Unlike the defects folder,
  this one is allowed to hold files for as long as the ideas are still
  thoughts — there is no gate on it and no CI check, though best practice
  would be to remove the file once the idea is captured in a more formal
  location. Ideally, no PR to main would still contain files in this folder.

## The folder's shape

```
docs/informal-idea-backlog/
  README.md                       this file, always
  short-slug.md                   one per idea
```

A file is one idea and nothing else. A file that holds three ideas is
three files.

## Naming

`short-slug.md`, a few words in kebab-case that say what the idea is —
`a-key-for-the-buzzer.md`, `remember-the-last-range.md`. No numbers: an
idea's identity is the issue it becomes, and a number would go stale
when the file is renamed or the idea merges with another.

Each file has the same shape, and it is short:

| Section | What it holds |
| --- | --- |
| **Idea** | one or two sentences: what the meter could do |
| **Why** | what it would be good for, in one line |
| **Open questions** | what has to be decided before it could be an issue — or "none" |
| **Notes** | anything else worth keeping: links, pictures, half-formed thoughts |

## The list

| Idea | Status |
| --- | --- |
| _(none yet)_ | — |

## Where an idea goes next

| The idea is | It becomes |
| --- | --- |
| a bug in what the firmware does now | a file in [the current defects folder](../current-defects/), or an issue directly |
| a feature the firmware should have | a GitHub issue, then [the backlog](../backlog.md) |
| a change to how the project is built or run | a GitHub issue |

The backlog and the wishlist are the formal places:
[backlog.md](../backlog.md) is what is planned, with the reasoning and
the acceptance criteria; [wishlist.md](../wishlist.md) is why the other
ideas are possible or not. This folder is only the queue in front of
them.
