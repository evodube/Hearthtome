#!/usr/bin/env python3
"""Writes the translators' template, assets/translations/Hearthtome_ENGLISH.txt: every line of the rite's English, from
Tr("..."), TrF("..."), N_("..."), L("...") and Hint("...") in the plugin's code, the rite's own words (src/sim/Rite.cpp:
the schools, the tomes, the difficulties, the grades, the lead instruments) and the songs' names (assets/songs/songs.json).
--check fails if the file in the repo is out of date."""
import json, pathlib, re, sys

root = pathlib.Path(__file__).resolve().parent.parent
out = root / "assets" / "translations" / "Hearthtome_ENGLISH.txt"
lit = r'"((?:[^"\\]|\\.)*)"'
marked = re.compile(r'\b(?:Tr|TrF|N_|L|Hint)\(\s*' + lit)

def unescape(s):
    return bytes(s, "utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8")

lines = []
def add(s, raw=False):
    s = s if raw else unescape(s)
    if s and (re.search(r"[A-Za-z]", s) or "{" in s) and s not in lines:
        lines.append(s)

for f in sorted(list((root / "src" / "plugin").glob("*.cpp")) + list((root / "src" / "plugin").glob("*.inl"))):
    for m in marked.finditer(f.read_text(encoding="utf-8")):
        add(m.group(1))
# the rite's words
sim = (root / "src" / "sim" / "Rite.cpp").read_text(encoding="utf-8")
for block in ("kSchoolsT", "kTiersT", "kDiffsT"):
    body = re.search(block + r"\[[^\]]*\]\s*=\s*\{(.*?)\n\t\t\};", sim, re.S).group(1)
    for row in re.finditer(r"\{\s*" + lit, body):
        add(row.group(1))
for fn in ("DiffWord", "LeadWords"):
    body = re.search(r"const char\*\s+" + fn + r"\(.*?\n\t\}", sim, re.S).group(0)
    for m in re.finditer(r'\?\s*' + lit + r'|:\s*' + lit, body):
        s = m.group(1) or m.group(2)
        if s and " " in s or (s and s[0].isupper()):
            add(s)
for m in re.finditer(r'grade = ' + lit, sim):
    add(m.group(1))
add("Failed")
band = (root / "src" / "music" / "Band.cpp").read_text(encoding="utf-8")
for arr in ("kLeadName", "kLeadWords"):
    body = re.search(arr + r"\[kLeads\]\s*=\s*\{(.*?)\};", band, re.S).group(1)
    for m in re.finditer(lit, body):
        add(m.group(1))
songs = json.loads((root / "assets" / "songs" / "songs.json").read_text(encoding="utf-8"))
for school in songs.values():
    for s in school:
        add(s["name"], raw=True)

head = """// Hearthtome's words. To translate: copy this file to Hearthtome_<LANGUAGE>.txt in the same folder (the game's
// language as Skyrim.ini's sLanguage has it: KOREAN, FRENCH, GERMAN, RUSSIAN, CHINESE, JAPANESE, POLISH, SPANISH,
// ITALIAN...) and write each line's translation after its TAB, in place of the English. Save as UTF-16 LE (as the
// game's own translation files) or UTF-8.
// - The English before the TAB must stay exactly as it is: it's how the line is found.
// - {} is a gap filled in (a spell's name, a number). Keep as many as the English has. To put them in another order,
//   number them: {0} is the first, {1} the second ("{} {}" -> "{1} ({0})").
// - A line you leave out, or leave English, stays English. Lines starting with // are notes.
// - Spell names are the game's own (from your game's translation), not in here. The songs' names are.
// - In game: Mod Configuration (SKSE Menu Framework) > Hearthtome > Language > Reload the translation shows changes
//   without a restart; Hearthtome.log lists every line it showed that isn't translated yet.
"""
body = head + "".join(f"{l.replace(chr(92), chr(92) * 2).replace(chr(10), chr(92) + 'n')}\t{l.replace(chr(92), chr(92) * 2).replace(chr(10), chr(92) + 'n')}\n" for l in lines)
data = b"\xff\xfe" + body.replace("\n", "\r\n").encode("utf-16-le")
if "--check" in sys.argv:
    if not out.exists() or out.read_bytes() != data:
        print("assets/translations/Hearthtome_ENGLISH.txt is out of date: run python tools/translations.py")
        sys.exit(1)
    print(f"translation template up to date ({len(lines)} lines)")
else:
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print(f"wrote {out.relative_to(root)}: {len(lines)} lines")
