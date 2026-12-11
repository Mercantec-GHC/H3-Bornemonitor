# H3-Bornemonitor
Børnemonitor – H3 2026 slutprojekt (Arduino Oplà, MQTT, backend, frontend)

## Status – afsluttet december 2026

MVP er færdig og kører på https://bornemonitor.mercantec.tech – seneste release [v0.3.0](https://github.com/Mercantec-GHC/H3-Bornemonitor/releases/tag/v0.3.0) (10.12.2026). Begge Arduino-enheder er testet med backenden i produktion.

Ikke lavet (nice to have): JWT-login (#13) og grænseværdier fra hjemmesiden (#14). Åbent hos Tetiana: tests af Arduino-koden (#27).

## Dokumenter

- [Projektbeskrivelse](docs/PROJEKTBESKRIVELSE.md) – hvad systemet skal kunne (Tetiana)
- [Struktur og funktionalitet](docs/STRUKTUR.md) – hvordan det hænger sammen, beslutninger og MVP (Andrii)
- [MQTT topics](docs/MQTT%20topics) – topics og JSON-format (Tetiana)
- [Funktioner i barnets Arduino](docs/child-arduino.md) – børneenheden (Tetiana)
- [Forældre-Arduino](docs/parent-arduino.md) – forældreenheden (Tetiana)
- [Backend](docs/backend.md) – status, kør lokalt og deploy (Andrii)
