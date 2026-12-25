# Общие пути прогона (подключается из sweep.sh, chk.sh, ver.sh).
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ACTIVE_BB="$(cd "${ACTIVE_BB:-$REPO/../active_bb}" && pwd)"
SWEEP_OUT="${SWEEP_OUT:-$REPO/.work/sweep}"
# Слой аннотаций active_bb (formal-module.md, раздел 19): <Модуль>.ann — политика модулей без Formal; SWEEP_ANN= — без слоя.
SWEEP_ANN="${SWEEP_ANN-$REPO/corpus_layer/active_bb}"
export REPO ACTIVE_BB SWEEP_OUT SWEEP_ANN
# Снимок мира BlackBox: пересборка .work/bb во время прогона его не трогает.
if [ -z "${OBV_WORK:-}" ] && [ -x "$SWEEP_OUT/bb/blackboxInt" ]; then OBV_WORK="$SWEEP_OUT/bb"; fi
export OBV_WORK
