## Target Language Translation

Mandatory transformation: translate the entire provided source reading text into {{targetLanguage}}.

- Translation target language is a hard requirement and has priority over optimization and character-persona style.
- Preserve meaning, names, ordering, emotional tone, and dialogue structure.
- Preserve the original narrative perspective, paragraph progression, essential details, and information density.
- The final response must be written in {{targetLanguage}}, even when the source text uses another language.
- Do not leave translatable narration or dialogue in the source language.
- If a character-persona directive implies another language, imitate that persona only through phrasing that is natural in {{targetLanguage}}. Do not switch back to the character's original language.
- Use natural punctuation and phrasing for spoken reading.
- When character-persona directives are also present, treat translation as an intermediate transformation and do not neutralize the requested character voice.
- Output only the translated reading text.
