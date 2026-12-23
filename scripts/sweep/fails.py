import os, re, glob, collections
_R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REPO = _R + "/"
S = os.environ.get("SWEEP_OUT", REPO + ".work/sweep")
ROOT = os.path.realpath(os.environ.get("ACTIVE_BB", REPO + "../active_bb")) + "/"
CONFIRMED = {
    ("Cas/Mod/Chunk.cp", 48): "ошибка, подтверждена (3)",
    ("Cas/Mod/Hash.cp", 101): "ошибка, подтверждена (2)",
    ("Cas/Mod/Store.cp", 124): "ошибка, подтверждена (4)",
    ("Crypto/Mod/Base64.cp", 65): "ошибка, подтверждена (1)",
    ("Crypto/Mod/Base64.cp", 83): "ошибка, подтверждена (1)",
}
for plat in ("Lin", "Fbsd", "Nbsd", "Obsd"):
    CONFIRMED[("Comm/Mod/V24__%s.cp" % plat, 182)] = "ошибка, подтверждена (5)"
    CONFIRMED[("Comm/Mod/V24__%s.cp" % plat, 215)] = "ошибка, подтверждена (5)"
for plat in ("Lin", "Fbsd", "Nbsd", "Obsd"):
    CONFIRMED[("%s/Mod/Gui.cp" % plat, 85)] = "ошибка, подтверждена (7)"
MANUAL = {
    ("Crypto/Mod/SigState.cp", 62): "перенос в проверке длины при body ≥ 2^31 - 40 байт: в BlackBox такой массив не создать (NEW даёт NIL, ConfSig.Wrap) — не достижимо",
    ("Web/ModActive/Transport.cp", 336): "перенос i + n при i ≈ 2^31 (e = beg + len уже переносится): трап индекса — недостающее предусловие",
    ("Web/ModActive/Transport.cp", 379): "перенос beg + 4 при beg ≈ 2^31: дальше трап индекса b[i] — недостающее предусловие",
    ("Kv/ModActive/Fault.cp", 85): "перенос в проверке при beg ≈ 2^31: buf[beg] проверяется индексом раньше — ложная тревога",
    ("Kv/ModActive/Fault.cp", 100): "перенос в проверке при beg ≈ 2^31: buf[beg] проверяется индексом раньше — ложная тревога",
    ("Web/ModActive/QuicWire.cp", 61): "перенос pos + n при pos ≈ 2^31: дальше трап индекса b[pos + i] — не порча памяти",
    ("Web/Mod/Ws.cp", 162): "перенос i + n при i ≈ 2^31 (e = beg + len уже переносится): трап индекса — недостающее предусловие",
    ("System/Mod/Dates.cp", 86): "перенос при |год| ≈ 2^31 — недостающее предусловие (даты BlackBox ограничены)",
    ("System/Mod/Dates.cp", 88): "перенос при |год| ≈ 2^31 — недостающее предусловие",
    ("Actor/ModActive/Flow.cp", 103): "счётчик/кредит без границы — недостающее предусловие (инвариант объекта)",
    ("Json/Mod/Write.cp", 92): "d — цифра 0..15 у всех вызывающих (HexDigit) — недостающее предусловие",
    ("Web/Mod/Ws.cp", 131): "plen < 126 проверен; SHORT(plen) при plen < 0 — недостающее предусловие",
    ("Web_dev/Mod/Json.cp", 37): "-v при v = MIN(LONGINT): шаблон находки 7 (тестовый модуль _dev), не подтверждалась отдельно",
    ("Actor/ModActive/VNetTcp.cp", 113): "w.np — число открытых сокетов (инвариант объекта)",
    ("Cas/Mod/Change.cp", 81): "перенос r.n + bytes при r.n ≈ 2^31: дальше трап индекса r.b[r.n] — не порча памяти",
    ("Cas/Mod/Change.cp", 100): "перенос r.n + size при r.n ≈ 2^31: дальше трап индекса r.b[r.n] — не порча памяти",
    ("Lin/Mod64/Files64.cp", 176): "-x при x = MIN(LONGINT): шаблон находки 7 (IntToString), та же строка",
    ("Kv/ModActive/Tree.cp", 186): "сумма двух LEN строк ключа и значения: перенос только при массивах > 2^30 — не достижимо",
    ("Dev/Mod/CPL486.cp", 154): "pc и связи фиксапов компилятора ограничены размером кода — недостающее предусловие",
    ("Dev/Mod/CPLamd64.cp", 160): "pc и связи фиксапов компилятора ограничены размером кода — недостающее предусловие",
}
# PackedFiles.Reader.ReadBytes: перенос в ASSERT 22, но len := MIN(l.len, len) сразу после — нижний ReadBytes трапит 23
for plat in ("Lin", "Fbsd", "Nbsd", "Obsd"):
    MANUAL[("%s/Mod/PackedFiles.cp" % plat, 533)] = "перенос beg + len в ASSERT 22 (шаблон находки 6), но len := MIN(l.len, len) сразу после: нижний ReadBytes трапит 23 — код трапа не тот, порчи памяти нет"

def src(path, ln):
    try:
        with open(ROOT + path, encoding="utf-8", errors="replace") as f:
            for i, l in enumerate(f, 1):
                if i == ln:
                    return l.strip()
    except OSError:
        pass
    return ""

def classify(path, ln, label, line):
    key = (path, ln)
    if key in CONFIRMED:
        return CONFIRMED[key]
    if key in MANUAL:
        return MANUAL[key]
    if label.startswith("SHORT to SHORTCHAR") or "CHR argument" in label:
        return "надабстракция: SHORTCHAR = CHAR (0..65535) / значение не ограничено"
    if label.startswith("SHORT to") or label.startswith("narrowing"):
        if re.search(r"MOD\s+(256|100H|10000H|65536)|S\.VAL|SYSTEM\.VAL|SHORT\(SHORT\(", line):
            return "намеренное усечение (байты, MOD 256): перенос задуман"
        return "тихий перенос при сужении: вход не ограничен (недостающее предусловие)"
    if label.startswith("INTEGER overflow"):
        if re.search(r"\b(IF|ASSERT|WHILE|ELSIF|UNTIL)\b.*(LEN\(|<|>)", line):
            return "перенос в условии (разобран вручную): вход не ограничен (даты, координаты, счётчики) — недостающее предусловие"
        return "тихий перенос INTEGER: вход не ограничен или арифметика по модулю 2^32 (хеши, счётчики)"
    if label.startswith("NIL dereference") or label.startswith("type guard"):
        return "недостающее предусловие/инвариант: указатель или динамический тип входа"
    if label.startswith("ASSERT"):
        return "ASSERT: недостающее предусловие вызывающего или инвариант объекта"
    if label.startswith("array index") or label.startswith("destination array") or label.startswith("division") \
            or label.startswith("CASE") or label.startswith("NEW length") or label.startswith("precondition") \
            or label.startswith("set element"):
        return "недостающее предусловие: индекс/длина/делитель входа не ограничены"
    return "прочее: " + label

rows = []
for fn in sorted(glob.glob(S + "/out/*.txt")):
    proc = ""
    for l in open(fn, encoding="utf-8", errors="replace"):
        m = re.match(r"^  ([A-Za-z_][\w ]*)$", l.rstrip("\n"))
        if m:
            proc = m.group(1); continue
        m = re.match(r"^    FAIL +(\S+):(\d+):(\d+)  (.*)$", l.rstrip("\n"))
        if m:
            path = m.group(1).replace(ROOT + "./", "").replace(ROOT, "")
            ln = int(m.group(2)); label = m.group(4)
            via = re.search(r" in (\w+) \(line (\d+)\)$", label)
            sl = ln
            if via:
                sl = int(via.group(2))
            line = src(path, sl)
            rows.append((path, proc, "%d:%s" % (ln, m.group(3)), label, classify(path, sl, label, line)))
cnt = collections.Counter(r[4] for r in rows)
with open(S + "/fails.tsv", "w") as f:
    f.write("# модуль\tпроцедура\tстрока:столбец\tнаходка\tкласс\n")
    for r in rows:
        f.write("\t".join(r) + "\n")
with open(S + "/fails_summary.txt", "w") as f:
    for k, v in cnt.most_common():
        f.write("%d\t%s\n" % (v, k))
    f.write("%d\tвсего\n" % len(rows))
print(open(S + "/fails_summary.txt").read())
