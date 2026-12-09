"""Показать датчики пульса (0x180D) и каденса/скорости (0x1816) в эфире.

    tools/.venv/bin/python tools/ble/sensors_scan.py
"""
import asyncio
from bleak import BleakScanner
from bleak.uuids import normalize_uuid_16

HR = normalize_uuid_16(0x180D)
CSC = normalize_uuid_16(0x1816)


async def main():
    seen = {}
    def cb(dev, adv):
        kinds = [k for u, k in ((HR, "пульс"), (CSC, "каденс/скорость")) if u in adv.service_uuids]
        if kinds:
            seen[dev.address] = (adv.local_name or dev.name or "(без имени)", adv.rssi, kinds,
                                 {str(k): v.hex() for k, v in adv.manufacturer_data.items()})
    async with BleakScanner(cb):
        await asyncio.sleep(12)
    if not seen:
        print("Датчиков пульса и каденса в эфире нет")
    for name, rssi, kinds, man in sorted(seen.values(), key=lambda x: -x[1]):
        print(f"{rssi:4} dBm  {name:20}  {', '.join(kinds)}  {man}")

asyncio.run(main())
