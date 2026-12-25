# Architecture

The candidate separates the vehicle bus, protected power conversion, functional USB isolation island and local host transport. All interfaces are engineering designs. Consult the editable schematic for the actual connectivity.

| Component | Purpose |
|---|---|
| ESP32-S31-WROOM-3-N16R16V | Candidate compute/Wi-Fi/USB controller |
| TCAN1044A ×2 | CAN FD transceivers |
| L9637 | K-line transceiver |
| LAN8742A + magnetics | 100BASE-TX PHY and coupling design |
| ISOUSB211 | USB High-Speed functional isolation |
| UCC33420 | Isolated 5 V power for USB island |
| TPS2121 | Vehicle priority / USB backup power switching |
| Hardware inhibit and watchdog | Fail-silent supervision |
| USB-C receptacle | Power and local CDC-NCM host access |

The USB wired and local SoftAP paths share the host protocol/UI. The firmware limits radio power and does not run IP forwarding or NAT; power policy constrains simultaneous paths. Six-layer PCB geometry and functional isolation are described in [fabrication notes](../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md).

The logical layers are: transport drivers → session and electrical-state supervisor → protocol/service classification → API/UI. The host simulator uses the same portable core with synthetic data. Application acceptances are not inferred from a compile or simulator test. See [validation](VALIDATION.md).
