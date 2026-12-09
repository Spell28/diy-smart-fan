"""Стресс-тест моста: многократно подключиться к ESP32 как телефон и отключиться.

    tools/.venv/bin/python tools/ble/connect_stress.py 10      # 10 циклов

Цикл засчитан, если пришли данные: подключиться мало, мост должен пересылать.
Станок для этого должен быть включён. Хоть одна неудача — код выхода 1.
"""
import asyncio
import random
import sys

from bleak import BleakClient, BleakScanner
from bleak.uuids import normalize_uuid_16

FTMS = normalize_uuid_16(0x1826)
INDOOR_BIKE = normalize_uuid_16(0x2AD2)
HR = normalize_uuid_16(0x2A37)
HR_SERVICE = normalize_uuid_16(0x180D)


async def find():
    return await BleakScanner.find_device_by_filter(
        lambda d, adv: FTMS in adv.service_uuids and HR_SERVICE in adv.service_uuids,
        timeout=20)


async def main(n: int) -> bool:
    ok = 0
    for i in range(1, n + 1):
        dev = await find()
        if not dev:
            print(f"{i}: мост не виден в эфире")
            await asyncio.sleep(3)
            continue
        hold = random.uniform(1, 12)
        packets = 0
        def cb(*_):
            nonlocal packets
            packets += 1
        try:
            async with BleakClient(dev, timeout=15) as c:
                await c.start_notify(INDOOR_BIKE, cb)
                await c.start_notify(HR, cb)
                await asyncio.sleep(hold)
            if packets > 0:
                ok += 1
            print(f"{i}: держал {hold:4.1f} с, пакетов {packets}" + ("" if packets else " — НЕ засчитан"))
        except Exception as e:
            print(f"{i}: ошибка {e!r}")
        await asyncio.sleep(random.uniform(0.5, 3))
    print(f"Готово: {ok} из {n}")
    return ok == n

sys.exit(0 if asyncio.run(main(int(sys.argv[1]) if len(sys.argv) > 1 else 10)) else 1)
