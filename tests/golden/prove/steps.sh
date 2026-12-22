# step ID PACKET CACHE-IN STDERR-SUBSTRING -- ARGS (frozen by scripts/freeze_goldens.py)
# CACHE-IN: - (no --cache), new (fresh cache), or a file in this directory
step plain1 goal114 - '' --
step plain2 goal114 - '' -- --json
step plain3 goal114 - '' -- --json --show-proof
step plain4 closed - '' --
step plain5 closed - '' -- --json
step plain6 closed - '' -- --json --show-proof
step plain7 simple - '' --
step plain8 simple - '' -- --json
step plain9 simple - '' -- --json --show-proof
step plain10 false - '' --
step plain11 false - '' -- --json
step plain12 false - '' -- --json --show-proof
step g114a goal114 new '' -- --json
step g114b goal114 g114b.cache-in.json '' -- --json
step life1 closed new '' -- --json
step life2 closed life2.cache-in.json '' -- --json
step life3 variant life3.cache-in.json '' -- --json
step life4 simple life4.cache-in.json '' -- --json
step life5 variant2 life5.cache-in.json '' -- --json
step life6 closed life6.cache-in.json '' -- --json
step life7 variant2 life7.cache-in.json LEGACY_UNRECOVERABLE -- --json
step bad1 closed bad1.cache-in.json CACHE_ENTRY_UNRECOVERABLE -- --json
step agent1 closed - '' -- --json --agent-cmd 'cat >/dev/null; echo '"'"''"'"'' --agent-timeout-ms 300
step agent2 closed - '' -- --json --agent-cmd 'cat >/dev/null; echo '"'"'{"node": "Hyp", "name": "zz"}'"'"'' --agent-timeout-ms 300
step agent3 closed - '' -- --json --agent-cmd 'cat >/dev/null; echo oops >&2; exit 3' --agent-timeout-ms 300
step agent4 closed - '' -- --json --agent-cmd 'sleep 5' --agent-timeout-ms 300
