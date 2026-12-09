"""Исследование станка ThinkRider по Bluetooth.

Компьютер подключается вместо приложения: записывает рекламу станка, все сервисы
и характеристики, а в режиме erg ещё и управляет нагрузкой. Ответы станка пишутся
в tools/ble/dumps/, по этим записям сделан мост.

Запуск (из корня проекта):
    tools/.venv/bin/python tools/ble/trainer_probe.py scan           # посмотреть эфир
    tools/.venv/bin/python tools/ble/trainer_probe.py dump           # реклама + все характеристики
    tools/.venv/bin/python tools/ble/trainer_probe.py erg            # dump + ERG 150 Вт и 200 Вт
    tools/.venv/bin/python tools/ble/trainer_probe.py erg --hold 60  # секунд на каждую мощность
"""

import argparse
import asyncio
import json
import struct
import sys
import time
from datetime import datetime
from pathlib import Path

from bleak import BleakClient, BleakScanner
from bleak.uuids import normalize_uuid_16

DUMPS = Path(__file__).parent / "dumps"

FTMS = normalize_uuid_16(0x1826)
CP_SERVICE = normalize_uuid_16(0x1818)
INDOOR_BIKE = normalize_uuid_16(0x2AD2)
CP_MEASUREMENT = normalize_uuid_16(0x2A63)
FTMS_STATUS = normalize_uuid_16(0x2ADA)
FTMS_CONTROL = normalize_uuid_16(0x2AD9)
TRAINING_STATUS = normalize_uuid_16(0x2AD3)

NAMES = {
    0x1800: "Generic Access", 0x1801: "Generic Attribute", 0x180A: "Device Information",
    0x180D: "Heart Rate", 0x180F: "Battery", 0x1816: "Cycling Speed and Cadence",
    0x1818: "Cycling Power", 0x1826: "Fitness Machine (FTMS)",
    0x2A00: "Device Name", 0x2A01: "Appearance", 0x2A19: "Battery Level",
    0x2A23: "System ID", 0x2A24: "Model Number", 0x2A25: "Serial Number",
    0x2A26: "Firmware Revision", 0x2A27: "Hardware Revision", 0x2A28: "Software Revision",
    0x2A29: "Manufacturer Name", 0x2A37: "Heart Rate Measurement",
    0x2A5B: "CSC Measurement", 0x2A5C: "CSC Feature", 0x2A5D: "Sensor Location",
    0x2A63: "Cycling Power Measurement", 0x2A65: "Cycling Power Feature",
    0x2A66: "Cycling Power Control Point", 0x2ACC: "Fitness Machine Feature",
    0x2AD2: "Indoor Bike Data", 0x2AD3: "Training Status",
    0x2AD6: "Supported Resistance Level Range", 0x2AD8: "Supported Power Range",
    0x2AD9: "Fitness Machine Control Point", 0x2ADA: "Fitness Machine Status",
}

CONTROL_RESULTS = {1: "успех", 2: "не поддерживается", 3: "неверный параметр",
                   4: "не получилось", 5: "управление не разрешено"}


def uuid_name(uuid: str) -> str:
    u = uuid.lower()
    if u.endswith("-0000-1000-8000-00805f9b34fb") and u.startswith("0000"):
        short = int(u[4:8], 16)
        return f"0x{short:04X} {NAMES.get(short, '')}".strip()
    if u.startswith("6e40fec1"):
        return f"{uuid} Tacx FE-C"
    return uuid


class Log:
    """Пишет события и в консоль, и в файл JSON Lines."""

    def __init__(self, mode: str):
        DUMPS.mkdir(exist_ok=True)
        stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        self.path = DUMPS / f"trainer_{mode}_{stamp}.jsonl"
        self.f = self.path.open("w", encoding="utf-8")
        self.t0 = time.monotonic()

    def event(self, kind: str, text: str = "", **data):
        t = round(time.monotonic() - self.t0, 3)
        self.f.write(json.dumps({"t": t, "kind": kind, **data}, ensure_ascii=False) + "\n")
        self.f.flush()
        if text:
            print(f"[{t:7.1f}] {text}", flush=True)


# ---------- расшифровка данных станка ----------

def decode_indoor_bike(b: bytes) -> dict:
    flags = struct.unpack_from("<H", b, 0)[0]
    i, out = 2, {}
    def take(fmt):
        nonlocal i
        v = struct.unpack_from(fmt, b, i)
        i += struct.calcsize(fmt)
        return v[0] if len(v) == 1 else v
    if not flags & 0x0001: out["speed_kmh"] = take("<H") / 100
    if flags & 0x0002: out["avg_speed_kmh"] = take("<H") / 100
    if flags & 0x0004: out["cadence_rpm"] = take("<H") / 2
    if flags & 0x0008: out["avg_cadence_rpm"] = take("<H") / 2
    if flags & 0x0010:
        lo, hi = take("<HB"); out["distance_m"] = lo | (hi << 16)
    if flags & 0x0020: out["resistance"] = take("<h")
    if flags & 0x0040: out["power_w"] = take("<h")
    if flags & 0x0080: out["avg_power_w"] = take("<h")
    if flags & 0x0100: take("<HHB")
    if flags & 0x0200: out["hr_bpm"] = take("<B")
    if flags & 0x0400: take("<B")
    if flags & 0x0800: out["elapsed_s"] = take("<H")
    out["flags"] = f"0x{flags:04X}"
    return out


def decode_cp_measurement(b: bytes) -> dict:
    flags, power = struct.unpack_from("<Hh", b, 0)
    return {"power_w": power, "flags": f"0x{flags:04X}"}


def decode_control_point(b: bytes) -> str:
    if len(b) >= 3 and b[0] == 0x80:
        return f"ответ на команду 0x{b[1]:02X}: {CONTROL_RESULTS.get(b[2], f'код {b[2]}')}"
    return b.hex(" ")


# ---------- режимы ----------

async def scan(log: Log, seconds: float):
    """Записывает рекламу всех устройств; возвращает станок (dev, adv) или None."""
    print(f"Слушаю эфир {seconds:.0f} с…")
    found = {}

    def on_adv(dev, adv):
        found[dev.address] = (dev, adv)

    async with BleakScanner(on_adv):
        await asyncio.sleep(seconds)

    trainer = None
    for dev, adv in sorted(found.values(), key=lambda x: -(x[1].rssi or -999)):
        name = adv.local_name or dev.name or ""
        services = [uuid_name(u) for u in adv.service_uuids]
        log.event("advert", address=dev.address, name=name, rssi=adv.rssi,
                  services=adv.service_uuids,
                  service_data={k: v.hex() for k, v in adv.service_data.items()},
                  manufacturer={str(k): v.hex() for k, v in adv.manufacturer_data.items()},
                  tx_power=adv.tx_power)
        if name or FTMS in adv.service_uuids:
            print(f"  {adv.rssi:4} dBm  {name or '(без имени)'}  {', '.join(services)}")
        is_trainer = name.lower().startswith("think") or FTMS in adv.service_uuids
        if is_trainer and trainer is None:
            trainer = (dev, adv)

    print(f"Всего устройств в эфире: {len(found)}")
    if trainer:
        dev, adv = trainer
        print(f"\nСтанок найден: {adv.local_name or dev.name}")
        for k, v in adv.service_data.items():
            print(f"  служебные данные {uuid_name(k)}: {v.hex(' ')}")
        for k, v in adv.manufacturer_data.items():
            print(f"  данные производителя 0x{k:04X}: {v.hex(' ')}")
        log.event("trainer_found", address=dev.address, name=adv.local_name or dev.name)
    else:
        print("\nСтанок не найден. Он включён? MyWhoosh на телефоне закрыт?")
    return trainer


async def dump_gatt(client: BleakClient, log: Log):
    """Все сервисы, характеристики, свойства и значения, которые можно прочитать."""
    print("\nСервисы и характеристики:")
    for svc in client.services:
        print(f"\n■ {uuid_name(svc.uuid)}")
        log.event("service", uuid=svc.uuid, name=uuid_name(svc.uuid))
        for ch in svc.characteristics:
            value = None
            if "read" in ch.properties:
                try:
                    value = bytes(await client.read_gatt_char(ch))
                except Exception as e:
                    log.event("read_error", uuid=ch.uuid, error=str(e))
            descs = []
            for d in ch.descriptors:
                dv = None
                try:
                    dv = bytes(await client.read_gatt_descriptor(d.handle)).hex()
                except Exception:
                    pass
                descs.append({"uuid": d.uuid, "handle": d.handle, "value": dv})
            text = ""
            if value is not None:
                printable = value.decode("utf-8", "replace") if value and all(32 <= c < 127 for c in value) else ""
                text = f" = {value.hex(' ')}" + (f"  «{printable}»" if printable else "")
            print(f"  • {uuid_name(ch.uuid)}  [{', '.join(ch.properties)}]{text}")
            log.event("characteristic", service=svc.uuid, uuid=ch.uuid, name=uuid_name(ch.uuid),
                      handle=ch.handle, properties=ch.properties,
                      value=value.hex() if value is not None else None, descriptors=descs)


async def subscribe_all(client: BleakClient, log: Log, state: dict):
    """Подписка на все уведомления; живые цифры печатаются раз в 2 секунды."""
    last_print = 0.0

    def handler_for(uuid):
        def h(_, data: bytearray):
            nonlocal last_print
            b = bytes(data)
            # Сначала сырые байты: обрезанный пакет не разобрать, но в записи он нужен.
            log.event("notify", uuid=uuid, name=uuid_name(uuid), hex=b.hex())
            try:
                if uuid == INDOOR_BIKE:
                    decoded = decode_indoor_bike(b)
                    state.update(decoded)
                    log.event("decoded", uuid=uuid, decoded=decoded)
                elif uuid == CP_MEASUREMENT:
                    decoded = decode_cp_measurement(b)
                    state["cp_power_w"] = decoded["power_w"]
                    log.event("decoded", uuid=uuid, decoded=decoded)
            except struct.error as e:
                log.event("decode_error", uuid=uuid, error=str(e),
                          text=f"обрезанный пакет {uuid_name(uuid)}: {b.hex(' ')}")
            if uuid == FTMS_CONTROL:
                print(f"           станок: {decode_control_point(b)}", flush=True)
                state["control_reply"] = b
                state["control_event"].set()
            elif uuid in (FTMS_STATUS, TRAINING_STATUS):
                print(f"           {uuid_name(uuid)}: {b.hex(' ')}", flush=True)
            now = time.monotonic()
            if now - last_print > 2 and "power_w" in state:
                last_print = now
                print(f"           мощность {state.get('power_w')} Вт, "
                      f"каденс {state.get('cadence_rpm')} об/мин, "
                      f"скорость {state.get('speed_kmh')} км/ч", flush=True)
        return h

    for svc in client.services:
        for ch in svc.characteristics:
            if "notify" in ch.properties or "indicate" in ch.properties:
                try:
                    await client.start_notify(ch, handler_for(ch.uuid))
                    log.event("subscribed", uuid=ch.uuid, name=uuid_name(ch.uuid),
                              text=f"Подписка: {uuid_name(ch.uuid)}")
                    print(f"  подписка: {uuid_name(ch.uuid)}")
                except Exception as e:
                    log.event("subscribe_error", uuid=ch.uuid, error=str(e))
                    print(f"  не удалось подписаться на {uuid_name(ch.uuid)}: {e}")


async def control(client: BleakClient, log: Log, state: dict, payload: bytes, label: str):
    """Команда в Control Point и ожидание ответа станка."""
    state["control_event"].clear()
    log.event("write", uuid=FTMS_CONTROL, hex=payload.hex(), label=label,
              text=f"→ {label}  ({payload.hex(' ')})")
    await client.write_gatt_char(FTMS_CONTROL, payload, response=True)
    try:
        await asyncio.wait_for(state["control_event"].wait(), timeout=5)
    except asyncio.TimeoutError:
        log.event("no_reply", label=label, text="   ответа нет за 5 с")


async def release_load(client: BleakClient, log: Log, state: dict):
    """Снять нагрузку. Не прошёл Stop — всё равно пробуем Reset."""
    for payload, label in ((bytes([0x08, 0x01]), "Stop"), (bytes([0x01]), "Reset")):
        try:
            await control(client, log, state, payload, label)
        except Exception as e:
            log.event("write_error", label=label, error=str(e), text=f"   {label} не отправлен: {e}")


async def erg_test(client: BleakClient, log: Log, state: dict, hold: int):
    if not any(ch.uuid == FTMS_CONTROL for s in client.services for ch in s.characteristics):
        print("У станка нет FTMS Control Point — ERG через FTMS невозможен.")
        return
    print("\n=== ERG-тест. Крутите педали ровно, каденс около 85–90 ===")
    await asyncio.sleep(10)  # спокойная разминка, заодно пишем поток данных
    await control(client, log, state, bytes([0x00]), "Request Control")
    try:
        await control(client, log, state, bytes([0x07]), "Start / Resume")
        for watts in (150, 200):
            await control(client, log, state, bytes([0x05]) + struct.pack("<h", watts),
                          f"Установить {watts} Вт")
            log.event("phase", watts=watts, text=f"   держим {watts} Вт {hold} с")
            await asyncio.sleep(hold)
    finally:
        # И по Ctrl+C: иначе станок остался бы под нагрузкой.
        await release_load(client, log, state)
    await asyncio.sleep(3)


async def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["scan", "dump", "erg"])
    ap.add_argument("--scan-time", type=float, default=10)
    ap.add_argument("--hold", type=int, default=45, help="секунд на каждую мощность")
    ap.add_argument("--watch", type=int, default=20, help="секунд слушать поток в режиме dump")
    args = ap.parse_args()

    log = Log(args.mode)
    print(f"Запись: {log.path}")
    trainer = await scan(log, args.scan_time)
    if args.mode == "scan" or not trainer:
        return

    dev, _ = trainer
    print("\nПодключаюсь к станку…")
    state = {"control_event": asyncio.Event()}
    async with BleakClient(dev, timeout=20) as client:
        log.event("connected", text="Подключено", mtu=client.mtu_size)
        await dump_gatt(client, log)
        print("\nПодписываюсь на уведомления:")
        await subscribe_all(client, log, state)
        if args.mode == "erg":
            await erg_test(client, log, state, args.hold)
        else:
            print(f"\nСлушаю поток {args.watch} с — можно покрутить педали.")
            await asyncio.sleep(args.watch)
    log.event("done", text="Готово, станок отключён")
    print(f"\nФайл с записью: {log.path}")


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        sys.exit(1)
