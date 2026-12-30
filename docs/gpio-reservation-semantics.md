# GPIO reservation and ownership semantics

GPIO metadata distinguishes permanent hardware reservations, temporary system reservations, and user runtime ownership.

| State | Owner | `reserved` | Dashboard status |
|---|---|---:|---|
| Available GPIO | `NONE` | `false` | AVAILABLE |
| User peripheral (OUTPUT/INPUT) | `PERIPHERAL` | `false` | USED |
| ADC assignment | `ADC` | `false` | USED |
| External Reset | `EXTERNAL_RESET` | `true` | RESERVED |
| Deep Sleep temporary claim | `DEEP_SLEEP` | `true` | RESERVED |
| Onboard LED test | `ONBOARD_LED` | `true` | RESERVED |
| Hardware-reserved pin | n/a | `true` | RESERVED |

`isRuntimeReserved()` is a metadata/UI classification: it returns true only for system-owned GPIO resources. `isRuntimeOwned()` is the access-control check and returns true for every non-NONE owner. Legacy GPIO configure/read/write methods must continue rejecting every runtime-owned pin.

This separation prevents a user OUTPUT assignment from being described as a system function while preserving strict GPIO ownership enforcement. `owner` and `owner_id` remain authoritative for identifying the exact runtime owner.
