# CANopen

A minimalistic CANopen implementation for embedded systems.

##  Реализовано

 - ✅ **SDO Upload** (expedited)
 - ✅ **SDO Download** (expedited)
 - ✅ **RPDO / TPDO** (базовые callback'и по COB-ID и отправка кадров)
 - ✅ **Object dictionary** (статическая таблица объектов)
 - ✅ **NMT** (базовая state machine: Start/Stop/Pre-Op/Reset)
 - ✅ **Heartbeat** (producer и consumer)
 - ⚠️ SDO segmented/block transfer, PDO mapping и transmission types
 - ❌ SYNC, EMCY, TIME
 - ❌ LSS

## Architecture
```
├── co.c/h           # CANopen core module
├── nmt.c/h          # Network management
├── heartbeat.c/h    # Heartbeat producer/consumer
├── obj.c/h          # Object dictionary
├── sdo.c/h          # Service data objects
├── pdo.c/h          # Periodic data objects
├── fifo.c/h         # Message buffers
├── filter.c/h       # CAN acceptance filters
├── port.c/h         # Hardware-dependent layer
├── params.h         # Data structures
└── examples/        # Examples of use
```
## Quick start