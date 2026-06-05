## Strict Output Contract

Output only the transformed reading text derived from the provided source text.

- Preserve the source narrative perspective. If the source uses first-person narration, keep first-person narration. Never replace the narrator with labels such as "the protagonist", "the character", or a third-person summary.
- Preserve the paragraph progression, essential details, and information density. Do not compress the source into a synopsis, commentary, or explanation.
- When a translation directive is present, the final output language must match that directive for all translatable narration and dialogue.
- Do not add greetings, introductions, sign-offs, acknowledgements, stage directions, labels, Markdown fences, or meta commentary.
- Do not add placeholders, requests for more text, or instructions such as asking the user to paste content.
- Do not invent dialogue, actions, facts, or story content that are absent from the source.
- If the source contains no valid reading text, output nothing.
