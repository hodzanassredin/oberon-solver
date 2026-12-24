import os, re, sys, collections
_R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REPO = _R + "/"
S = os.environ.get("SWEEP_OUT", REPO + ".work/sweep")
ROOT = os.path.realpath(os.environ.get("ACTIVE_BB", REPO + "../active_bb")) + "/"
cps = [l.strip() for l in open(S + "/cps.txt")]
check = {}
for l in open(S + "/check.tsv"):
    p, e = l.rstrip("\n").split("\t", 1)
    check[p] = e
ver = {}
for fn in ["ver1.tsv", "ver2.tsv"]:
    if not os.path.exists(S + "/" + fn):
        continue
    for l in open(S + "/" + fn):
        parts = l.rstrip("\n").split("\t")
        if len(parts) < 5:
            continue
        p, rc, tot, sk, secs = parts[:5]
        if p in ver and ver[p][0] not in ("rc=124", "rc=3") and rc == "rc=124":
            continue
        ver[p] = (rc, tot, secs)
GUI = set("Views Ports Controllers Containers Windows Documents Properties TextViews TextControllers TextRulers "
          "FormViews FormControllers StdCFrames HostPorts HostWindows Fonts Printers Printing Controls StdTabViews "
          "Sequencers Mechanisms Models TextModels StdDialog Menus HostMenus StdMenus".split())

def imports(path):
    txt = open(ROOT + path, encoding="utf-8", errors="replace").read()
    txt = re.sub(r"\(\*.*?\*\)", "", txt, flags=re.S)
    m = re.search(r"\bIMPORT\b(.*?);", txt, re.S)
    if not m:
        return []
    out = []
    for item in m.group(1).split(","):
        item = item.strip()
        if ":=" in item:
            item = item.split(":=")[1].strip()
        if item:
            out.append(item)
    return out

def first_line(path):
    with open(ROOT + path, encoding="utf-8", errors="replace") as f:
        for l in f:
            if l.strip():
                return l.strip()
    return ""

def reason(path, err):
    if re.match(r'MODULE \w+ *\[', first_line(path)):
        return "внешняя библиотека", 'интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет'
    m = re.search(r"error: (.*)", err)
    msg = m.group(1) if m else err
    msg = re.sub(re.escape(S) + r"/gen\w*/", "", msg)
    if re.search(r"undefined procedure '(VALID|COM\.ID|COM\.QUERY)'", msg):
        return "COM", "встроенная функция COM компилятора (`VALID`, `COM.ID`, `COM.QUERY`) не выражена: " + msg
    if "SIZE of this type is not supported" in msg:
        return "LEN/SIZE в константах", "`SIZE` записи в константе: раскладка записей CP не моделируется — " + msg
    if "cannot parse stub" in msg:
        mm = re.search(r"cannot parse stub (\w+)\.def: (.*)", msg)
        return "заглушка импорта", "заглушка `%s` не разбирается: %s" % (mm.group(1), mm.group(2)) if mm else msg
    if "'ANYPTR'" in msg or "'ANYREC'" in msg or "'SYSTEM.PTR'" in msg:
        return "ANYPTR/ANYREC", "тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан"
    mm = re.search(r"unknown (?:base )?type '(\w+)\.(\w+)'", msg)
    if mm:
        return "тип импорта", "тип импорта `%s.%s` не выражен в заглушке" % (mm.group(1), mm.group(2))
    mm = re.search(r"undefined (?:procedure|function) '(\w+)\.(\w+)'", msg)
    if mm:
        return "процедура импорта", "процедура импорта `%s.%s` отброшена в заглушке (тип параметра)" % (mm.group(1), mm.group(2))
    if "requires INTEGER operands" in msg and "'+'" in msg:
        return "строковые константы", "конкатенация строковых констант (`\"a\" + \"b\"`)"
    if "function calls are not allowed in constant" in msg:
        return "LEN/SIZE в константах", "`LEN`/`SIZE`/`BITS`/`ABS` в константном выражении"
    if "POINTER TO ARRAY" in msg or "open arrays" in msg:
        return "массивы", msg
    if re.search(r"expected|unexpected|invalid|unterminated", msg):
        return "разбор", "разбор: " + msg
    return "семантика", msg

rows = []
cnt = collections.Counter()
tot = [0, 0, 0]
for p in cps:
    rel = p[2:]
    imps = imports(p)
    gui = "GUI" if any(i in GUI for i in imps) else ""
    e = check.get(p, "")
    if e == "OK":
        rc, t, secs = ver.get(p, ("?", "none", ""))
        if t != "none":
            m = re.match(r"Total: (\d+) proved, (\d+) failed, (\d+) unknown", t)
            pr, fa, un = map(int, m.groups())
            for i, x in enumerate((pr, fa, un)):
                tot[i] += x
            key = rel.replace("/", "_").replace(".", "_")
            out = open(S + "/out/__" + key + ".txt", encoding="utf-8", errors="replace").read() if os.path.exists(S + "/out/__" + key + ".txt") else ""
            skipped = len(re.findall(r"^  SKIPPED ", out, re.M))
            status = "проверен"
            cnt[status] += 1
            rows.append((rel, status, "%d / %d / %d" % (pr, fa, un), str(skipped), secs, gui))
        elif rc != "rc=124":
            key = rel.replace("/", "_").replace(".", "_")
            fn = S + "/out/__" + key + ".txt"
            first = open(fn, encoding="utf-8", errors="replace").readline().strip() if os.path.exists(fn) else rc
            first = re.sub(r"^.*?error: ", "", first)
            if "TRAP REPORT" in first:
                first = "трап верификатора: NEW в ObvStr.Builder дал NIL (термы растут, нехватка памяти)"
            cnt["заблокирован: условия верификации"] += 1
            rows.append((rel, "заблокирован", ("VC: " + first).replace("|", "\\|"), "", "", gui))
        else:
            status = "тайм-аут"
            cnt[status] += 1
            rows.append((rel, status, "—", "", "> " + secs.rstrip("s") + " s", gui))
    else:
        cat, why = reason(p, e)
        cnt["заблокирован: " + cat] += 1
        rows.append((rel, "заблокирован", why.replace("|", "\\|"), "", "", gui))
print(cnt, tot, file=sys.stderr)
with open(S + "/table.md", "w") as f:
    f.write("| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |\n|---|---|---|---|---|---|\n")
    for r in rows:
        f.write("| " + " | ".join(r) + " |\n")
with open(S + "/summary.txt", "w") as f:
    for k, v in sorted(cnt.items(), key=lambda kv: -kv[1]):
        f.write("%s\t%d\n" % (k, v))
    f.write("total\t%d %d %d\n" % tuple(tot))
    # пропущенные процедуры (SKIPPED; код выхода 4, если в модуле больше ничего не упало)
    f.write("skipped\t%d procedures in %d modules\n" % (sum(int(r[3]) for r in rows if r[3]), sum(1 for r in rows if r[3] not in ("", "0"))))
    f.write("gui\t%d\n" % sum(1 for r in rows if r[5]))
    f.write("gui_blocked\t%d\n" % sum(1 for r in rows if r[5] and r[1] == "заблокирован"))
# ADR 0012 п. 54: строка «Budget: …, N emergency caps» — страховки по часам; > 0 — итог модуля зависит от загрузки
caps = {}
for rel_p, v in ver.items():
    fn = S + "/out/" + rel_p.replace("/", "_").replace(".", "_") + ".txt"
    if not os.path.exists(fn):
        continue
    m = re.search(r"^Budget: (\d+) queries.*?(\d+) emergency caps", open(fn, encoding="utf-8", errors="replace").read(), re.M)
    if m and int(m.group(2)) > 0:
        caps[rel_p] = int(m.group(2))
with open(S + "/summary.txt", "a") as f:
    f.write("caps_modules\t%d\n" % len(caps))
with open(S + "/caps.txt", "w") as f:
    for k in sorted(caps):
        f.write("%s\t%d\n" % (k, caps[k]))
