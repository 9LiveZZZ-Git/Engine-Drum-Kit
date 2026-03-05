# Conversation Logging Rule

## MANDATORY: Log Every Prompt/Response Pair

After completing EVERY user request (before responding to the next message), you MUST
append a summary entry to `C:\EngineDrumKit\.claude\logs\conversation-log.md`.

## Entry Format

```markdown
---

### [STEP-NNN] short-title-slug
**Date:** YYYY-MM-DD HH:MM
**Tags:** `tag1` `tag2` `tag3`
**Phase:** dream | plan | design | code | ship | research | setup

#### Prompt
> One-line summary of what the user asked for.

#### Actions
- Bullet list of what was done (files read, created, modified, commands run)

#### Result
Brief summary of the outcome (2-3 sentences max).

#### Key Decisions
- Any architectural or design decisions made (if applicable)

#### References
- Links to files created/modified: `path/to/file.cpp`
```

## Rules

1. **Step numbering:** Increment `NNN` sequentially (001, 002, 003...).
2. **Slug:** Lowercase, hyphen-separated, max 5 words (e.g., `clone-audio-plugin-coder`).
3. **Tags:** Use descriptive tags for searchability. Common tags:
   - Topics: `dsp` `webview` `cmake` `parameters` `ui` `engine` `effects` `presets` `midi`
   - Actions: `research` `implement` `fix` `refactor` `setup` `plan` `review`
   - Engines: `piston` `rotary` `turbine` `stirling`
   - Components: `processor` `editor` `voice` `padbus` `master-fx` `synthesiser`
4. **Phase:** Which project phase this step belongs to.
5. **Be concise:** The log is a quick-reference index, not a transcript.
6. **Update the index:** After adding an entry, update `conversation-index.md` with the new step.

## Index File

Maintain `C:\EngineDrumKit\.claude\logs\conversation-index.md` as a searchable table:

```markdown
| Step | Slug | Tags | Phase | Summary |
|------|------|------|-------|---------|
| 001  | ...  | ...  | ...   | ...     |
```

## Searching

Users can search the log by:
- **Step number:** "What happened in step 5?" → look up STEP-005
- **Tag:** "Show me all DSP steps" → grep for `dsp` tag
- **Phase:** "What did we do in the plan phase?" → filter by phase
- **Keyword:** Any word in the slug, summary, or tags
