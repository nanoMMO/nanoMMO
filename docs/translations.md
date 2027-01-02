# Translations

The client speaks English and Romanian, plus a pseudo-language for testing, picked under Language on
the settings' Interface page (O), which applies at once. The choice is stored in `settings.txtpb` as
`Interface.language` (field 6).

| Language | Code |
|---|---|
| English | empty |
| Română | `ro` |
| Pseudo | `pseudo` |

Translated text covers the client's words, the content's names (items, skills, monsters and
their skills, NPCs, quests and their givers' lines, recipes, factions, Campus Martius's standards,
hairstyles, builds and lands), login server errors and world chat lines, which arrive as messages
(see [The servers' sentences](#the-servers-sentences)). The exceptions are under
[What stays English](#what-stays-english).

## How it works

Translations are gettext PO files in `client/assets/po/`, the English template `nanommo.pot` and a file per
language such as `ro.po`. The build copies the folder next to the client, and the web build preloads
it (see [The client in a browser](web.md)). The client parses them with the reader, `Catalog`
(`client/i18n/translations.h`), which handles contexts, plurals, multi-line strings, escapes and comments,
and skips fuzzy and untranslated entries, which show in English.

The code is in English and translates strings at display time with these calls.

| Call | What for | English, untranslated |
|---|---|---|
| `Tr("Sound")` | A string | `Sound` |
| `Tr("compass", "N")` | A string in a context, for one that could mean two things | `N` |
| `TrN("$0 aureus", "$0 aurei", n)` | The form of a plural for a count | The first for 1, the second for other counts |
| `TrLabel("Mute")` | An ImGui label, which ImGui takes as the widget's ID too | `Mute` |
| `N_("Walk")` | Marks a string in a table for the template, which `Tr` translates where it's shown | `Walk` |

- Placeholders `$0` to `$9` are filled by `absl::Substitute`, as in
  `absl::Substitute(Tr("$0 asks you to join $1."), from, guild)`, and translations can reorder them.
  A translation with a placeholder that the English lacks is dropped for the English.
- Plural forms follow the header's `Plural-Forms`. English has two, and Romanian three ("1 galben",
  "3 galbeni", "20 de galbeni"), by
  `nplurals=3; plural=(n==1 ? 0 : (n==0 || (n%100 > 0 && n%100 < 20)) ? 1 : 2);`. `PluralRule`
  parses the C expression (`?:`, `||`, `&&`, comparisons, `%`, numbers, brackets) and checks it picks
  a valid form for all counts.
- `GameButton` and `WarmButton` labels, `BeginPanel` titles, help lines, bottom-right button tooltips
  and the character creation steppers and swatches are translated by the helpers, and callers pass
  English.
- A widget keeps the English label as the ID (`TrLabel("Mute")` is `Fără sunet###Mute` in Romanian),
  which keeps windows in place on a language change and IDs distinct when translations coincide.
- Content names stay English in the content files, since `ClientHash` hashes them and the servers
  send them. They are translated at display in a context of kind and id (`client/i18n/names.h`), outside
  what client and server must agree on. A quest's "3 Spiders" is a separate plural, matching the
  English name plus s.

| Context | Names |
|---|---|
| `item 8`, `skill 3`, `monster 4`, `monster 4 skill 1`, `npc 2`, `quest 1`, `recipe 3`, `faction 1` | the content with that id |
| `point 1` | a standard in Campus Martius |
| `hair`, `build`, `land` | kinds without ids |

Grenze Gotisch, Commissioner and Alegreya have the Romanian letters, and the client merges Alegreya Sans into
them for the letters they lack, then Noto Sans Thai for Thai (`LoadFonts` in `client/ui/theme.cc`).

## Thai

Thai writes vowels and tone marks above and below a consonant, and a font moves them apart with layout
tables. ImGui draws a glyph per code point without those tables, which would put a tone mark on top of the
vowel under it, as in ตั้งค่า (Settings).

- Noto Sans Thai has the raised and the narrow marks as glyphs without a code point. `scripts/thai_fonts.py`
  gives them the unassigned code points U+0E5C to U+0E73 and leaves out the letters that aren't Thai, which
  makes 15 KB per weight.
- `StackThai` (`client/i18n/thai.h`) writes those code points into the translations as the client reads a PO
  file. The PO files keep plain Thai.
- ImGui fits the ascent and descent of a font into the text size, which would draw Thai a fifth smaller than the
  Latin letters beside it. `LoadFonts` enlarges it by 1.24 in Commissioner and by 1.11 in Alegreya.
- Marks land within a tenth of the letter size of where the layout tables put them, apart from the rare ฬ.
- Thai that players type in the chat isn't stacked, and long lines break at spaces or between letters, since
  Thai has no spaces between words.

![The settings in Thai, with the lines that aren't translated yet in English](screens/settings-thai.webp)

## The servers' sentences

A world has players in many languages and the servers don't track them, which leads them to send
text as a `Message` (`common/protocol/nanommo.proto`), the English with `$0` to `$9` as the key and an
arg per placeholder. The chat translates it while drawing, with `Translated` (`client/i18n/messages.h`),
and the login screen on the reply.

| Arg | What | In the player's language |
|---|---|---|
| `number` | A number | As it is |
| `name` | A name a player gave, a character's, a guild's or a world's, or a version | As it is, in all languages |
| `phrase` | A phrase inside the sentence, such as a number of aurei, or the rest of a list | Translated separately |
| `item`, `monster`, `npc`, `quest`, `skill`, `slot`, `faction`, `point` | The content's, by id, or a slot of the bag | `NameOf`, in a context, such as `item 8` |
| `count`, with an `item` or a `monster` | So many of it | A plural written for the item, "a Bone" and `$0 Bones`, or for the monster, `$0 Spiders` |

- Servers build sentences with `Msg` and plurals with `MsgN` (`common/protocol/messages.h`) from the
  English and a part per placeholder (a number, a `Name`, `Of` a content entry, or another sentence),
  as in `Msg("Your bag is full. Make room for $0 first.", Of(items, cap, 1))`. Each part also renders
  as English ("a Cap", "3 Bones") for the server tests, and `English` renders a whole message.
- A refusal is a `Refusal`, an `absl::Status` with the English as the message and the sentence as the
  payload, recovered by `SentenceOf`, which lets the world, bag and guild rules return statuses
  unchanged. A MySQL failure in a guild action reaches the player as "That didn't work. Try again."
  and the logs as it is.
- A plural carries the English for one and for more, and a count that picks the form as `TrN` does
  (`$0 aurei`, "a minute" and `$0 minutes`).
- Lists ("2 Bones, a Sword and 5 aurei") are built from `$0 and $1`, with `$0, $1` before the rest,
  which each language joins differently.
- Item counts use a plural per item in a context ("a Bone", `$0 Bones`), which `scripts/po.py`
  generates from the items file as `Counted` does on the servers, letting a language inflect counts
  with the item's gender.
- A login server reply has `why`, the sentence, and `error`, the English, which clients before
  0.96.0 show. It stays because clients of other versions read it to learn which version to get (see
  [Versions](releases.md#versions)).
- A speaking NPC such as a storyteller comes with the kind (`Chat.npc`), named in the player's
  language over an English story.
- The offline world runs the servers' rules and sends the same sentences.

## The workflow

`scripts/po.py` maintains the files and needs Python 3 alone.

```bash
# The template, from the client's sources and the content.
scripts/po.py extract
# Each language's file, with the template's strings merged into it.
scripts/po.py update
# What's out of date or wrong, as CI checks it.
scripts/po.py check
```

- `extract` collects strings passed to `Tr`, `TrN`, `TrLabel`, `N_` or a translating helper, sentences
  built with `Msg` or `MsgN` in `common/protocol/` and `server/`, the sentences of the emotes in
  `data/emotes.txtpb`, and content names with a plural per item, and writes `client/assets/po/nanommo.pot`
  deterministically with source locations. A `// Translators:` comment above a call goes with the
  string, and on the servers says what fills the placeholders. A sentence shared by servers and client, such as `$0 aurei`, is one entry.
- `update` merges the template into each `client/assets/po/*.po` like gettext's `msgmerge`. A slightly
  changed string keeps the old translation marked fuzzy, and removed strings stay at the end as
  obsolete in case they return.
- Translate new strings by hand or in a PO editor such as Poedit. A fuzzy entry shows in English
  until the mark is removed.
- `check` runs in CI's lint stage (see [Code style and checks](checks.md)) and prints each language's
  translated count. The client tests also read each PO file with the client's reader.

| `check` fails on | |
|---|---|
| Stale template | differs from what `extract` would write |
| Unmerged PO file | differs from `update`'s output |
| Unreadable PO file or plural rule | |
| Missing plural forms | fewer than the language's rule needs |
| Placeholder mismatch | placeholders differ from the English, though a plural's forms may drop the count (as Romanian's singular does) if together they cover the English's |
| `##` in a translation | ImGui would cut the label there |
| Wrong letters | such as ş for ș in Romanian |

## Another language

1. Copy `client/assets/po/nanommo.pot` to `client/assets/po/<code>.po`, with the language's code, such as `fr`, and in the
   header, `Language:` the code, and `Plural-Forms:` the language's rule, from
   [gettext's list](https://www.gnu.org/software/gettext/manual/html_node/Plural-forms.html).
2. Translate it, and run `scripts/po.py update` and `scripts/po.py check`.
3. Add it to `kLanguages`, in `client/i18n/translations.h`, with the name in that language.
4. Check the fonts have the letters for it. Alegreya Sans covers Latin, Greek and Cyrillic, Noto Sans
   Thai covers Thai, and the other fonts take their missing letters from them. Another script
   needs a font that covers it, merged in `LoadFonts`. The test `HasAGlyphForEachLetterOfTheTranslations`
   checks the languages on the list.

## Pseudo

Pseudo is generated from the template by `Pseudo` in `client/i18n/translations.h`, without a PO file.
Letters get accents (Ș, ț and ă where Romanian has them, é, ñ and the like elsewhere) and strings
grow by a third in brackets, "Settings" becoming "[Șéțțîñgș ~~~]". It shows strings not marked for
translation (plain English), strings a longer language would cut off, and letters a font can't draw.

## What stays English

- The storyteller's stories, which mvGPT tells in English, and the words it's given. The name over
  them is translated.
- Connection failure details from the system, after `Couldn't reach the server:`.
- Chat commands (`/g`, `/s`, `/trade`, `/duel`, `/invite`, `/war`), emotes such as `/wave`, the
  `yes` after `/duel`, and key letters, also inside the sentences that mention them.
- Names players give to characters, guilds and worlds.
- Server logs, which hold the sentences in English, and a login server's `error`, which is how a
  0.95.0 client learns it's turned away.

#### Romanian style

- The text doesn't address the player, as "tu" or "dumneavoastră". Buttons are nouns ("Ștergere",
  "Înrolare"), and sentences impersonal with "se" or noun phrases ("Ieșire din breasla $0.").
- An item or skill name that would need an article goes in quotes, „$0”, and counts from 20 take
  "de" ("20 de Oase").
- Faction names stay Latin and undeclined, after "facțiunea" ("Intrare în facțiunea Concordia.").
- Campus Martius is Câmpul lui Marte, the Romanian name of the field in Rome.
- A kill says who fell ("mordred a căzut în luptă cu arthur."), since "l-a" or "a ucis-o" would fix
  the victim's gender.
- ș and ț take commas below.

Why translations are PO files read by the client, with the content kept English, is
[decision 45](decisions/0045-translate-the-client-with-gettext-po-files-at-display-and-keep-the-content-english.md),
and why the servers send their sentences as English and args is
[decision 46](decisions/0046-the-servers-send-their-sentences-as-their-english-and-args-for-the-client-to-translate.md).
