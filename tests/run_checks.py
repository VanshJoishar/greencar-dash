#!/usr/bin/env python3
"""Portable validation of V2 UI/alerts; NOT an ESP32 firmware build."""
from pathlib import Path
from PIL import Image
import json,subprocess
root=Path(__file__).resolve().parents[1]
layout=json.loads((root/'src/ui/layout.json').read_text())
for name in ['race','engine','diag']:
 for r in list(layout[name].get('tiles',{}).values())+list(layout[name].get('right',{}).values())+list(layout[name].get('bottom',{}).values()):
  assert r[0]>=0 and r[1]>=0 and r[2]>0 and r[3]>0 and r[0]+r[2]<=800 and r[1]+r[3]<=444,(name,r)
for name in ['v2_race.png','v2_engine.png','v2_diagnostics.png','v2_alert_critical_on.png','v2_alert_critical_off.png']:
 with Image.open(root/'docs'/name) as im:assert im.size==(800,480)
objects=[*root.glob('src/ui/**/*.cpp'), root/'src/telemetry/wifi_telemetry.cpp']
for src in objects:
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror','-fsyntax-only','-I'+str(root/'tests/stubs'),'-I'+str(root/'src'),str(src)],check=True)
exe=root/'tests/alarms_host_test'
subprocess.run(['g++','-std=c++17','-I'+str(root/'tests/stubs'),'-I'+str(root/'src'),str(root/'src/ui/alarms.cpp'),str(root/'src/ecu/ecu_validity.cpp'),str(root/'tests/alarms_host_test.cpp'),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
exe.unlink(missing_ok=True)
exe=root/'tests/protocol_validity_test'
subprocess.run(['g++','-std=c++17','-I'+str(root/'tests/stubs'),'-I'+str(root/'src'),str(root/'src/ecu/ms_protocol.cpp'),str(root/'src/ecu/ecu_validity.cpp'),str(root/'tests/protocol_validity_test.cpp'),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
exe.unlink(missing_ok=True)
print('UI syntax, geometry, PNG resolutions: PASS')
