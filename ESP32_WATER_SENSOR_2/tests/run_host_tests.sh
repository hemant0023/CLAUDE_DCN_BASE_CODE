#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p /tmp/dcn_pump_test_sd
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
common=(-std=gnu11 -Wall -Wextra -Wformat=2 -Werror=implicit-function-declaration -Werror=format -Itests/stubs -Imain)
for unit in PUMP_CONTROL PUMP_BOARD PUMP_METER I2C_CONFIGURATION LCD_DISPLAY TCA9555_GPIO_EXT; do
  gcc "${common[@]}" -fsyntax-only "main/$unit.c"
  echo "PASS syntax: $unit.c (host SDK stubs)"
done
gcc "${common[@]}" -ffunction-sections -fdata-sections tests/test_pump.c -Wl,--gc-sections -lm -o "$tmp/pump"
"$tmp/pump"
gcc "${common[@]}" -ffunction-sections -fdata-sections tests/test_tca.c main/TCA9555_GPIO_EXT.c -Wl,--gc-sections -o "$tmp/tca"
"$tmp/tca"
sed -n '/^\/\* DCN slave bus:/,$p' main/UART_CONFIGURATION.c > "$tmp/rtu_fragment.inc"
gcc "${common[@]}" -I"$tmp" tests/test_rtu.c -o "$tmp/rtu"
"$tmp/rtu"
python3 - <<'PY'
import csv
rows=list(csv.DictReader(open('/tmp/dcn_pump_test_sd/test.csv')))
assert len(rows)==2 and all(None not in x for x in rows)
assert rows[0]['METER_FRESH']=='1' and rows[0]['V_AVG_V']=='415.0000'
assert rows[1]['METER_FRESH']=='0' and rows[1]['V_AVG_V']==''
assert rows[0]['DURATION_MS']=='90000'
print('PASS CSV header/row alignment and stale meter field handling')
PY
