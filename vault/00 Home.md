---
tags: [index]
---
# Coffee Scale — Project Vault

DIY battery-powered smart coffee scale: **HX711 + load cell**, **128×64 OLED**, **Seeed XIAO ESP32-C6**, **18650 + charger module**, **BLE** to phone and to an ESP32-C6 desktop pet, plus physical buttons for standalone use.

## Plan
- [[Roadmap Board]] — **Kanban board**: every task, spike, decision and purchase
- [[Milestones and TODO]] — **Roadmap v2**: plan review, milestones M0–M9 with outputs and exit criteria
- [[Roadmap and Open Questions|Decision Log]] — decisions made and why

## Research
- [[Scale Feature Landscape]] — what Acaia / Timemore / Decent / Felicita / Bookoo offer
- [[Scale Modes]] — the mode set worth building
- [[Brew Methods and Recipes]] — V60, AeroPress, espresso, etc. and whether to support per-method modes
- [[Core Algorithms]] — filtering, tare, auto-start, flow rate, stability
- [[Signal Chain Results]] — implemented chain, defaults, tuning findings (synthetic data so far)
- [[Bench Bring-up]] — checklist for the first day with the parts on the bench
- [[BLE Design]] — GATT layout, protocol compatibility, phone vs desktop-pet
- [[Prior Art]] — open-source projects to learn from

## Hardware
- [[Hardware and Power]] — HX711, XIAO C6, OLED, 18650, sleep budget

## Design
- [[UI and Buttons]] — screens and 1–3 button interaction
- [[Enclosure and Mounting]] — 3D-printed enclosure and load cell mount (after electronics)

> Note on sourcing: items marked **(verify)** come from my background knowledge, not a checked source. Web-sourced items link to their source.
