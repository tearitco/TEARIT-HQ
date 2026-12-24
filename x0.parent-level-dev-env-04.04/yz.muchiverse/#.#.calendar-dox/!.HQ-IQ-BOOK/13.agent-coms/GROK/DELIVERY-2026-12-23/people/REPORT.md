# WRITTEN-BY: grok 2026-12-23. Job 1 people names, voices, lines.

MADE the three data files. RAN the judge on debil:

```
awk -f judge_people.awk roster.pdl voices.kmap chat.pdl
JUDGE OK
```

Eight people, spawns h2 through h9: Aaron, Mateo, Owen, Caleb (male, slot 0) and Nora, Hana, Rosa, Willa (female, slot 1). Voices: am_adam, bm_daniel, am_liam, bm_george, af_bella, af_sky, bf_alice, bf_emma. Four US and four UK. Manners MADE: Aaron formal, Mateo jokey, Owen shy, Caleb steady, Nora warm, Hana curious, Rosa practical, Willa bright.

The judge cannot hear a line. READ the lines back: they are short spoken English and none name a housemate. Names are two syllables or one, all easy aloud. Willa and Hana are the ones a voice might flatten; they are still ordinary first names. No line was checked by playing Kokoro. NOT RUN: speech.
