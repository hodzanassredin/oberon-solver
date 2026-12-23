# Общие пути прогона (подключается из sweep.sh, chk.sh, ver.sh).
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ACTIVE_BB="$(cd "${ACTIVE_BB:-$REPO/../active_bb}" && pwd)"
SWEEP_OUT="${SWEEP_OUT:-$REPO/.work/sweep}"
export REPO ACTIVE_BB SWEEP_OUT
# Снимок мира BlackBox: пересборка .work/bb во время прогона его не трогает.
if [ -z "${OBV_WORK:-}" ] && [ -x "$SWEEP_OUT/bb/blackboxInt" ]; then OBV_WORK="$SWEEP_OUT/bb"; fi
export OBV_WORK
