# OpenWatch protocol spec (Phase 0 baseline)

This document freezes the outbound packet format migrated from Android PacketUtil.

## Common
- TX buffer size: 21 bytes
- Most command packets use mirrored head/tail bytes.

## Connection packet
- Name: CONNECTION_KEY
- Size: 21
- Value (hex): a0 b6 91 df 92 9a 92 90 8d 86 df 90 99 df 92 86 df 9e 88 8d a0

## Heart request packet
- Name: HEART_KEY
- Size: 21
- Value (hex): f5 96 87 9e d1 ab 97 9a df 93 90 8c 8b df 97 9a 9e 8d 8b d1 f5

## Time sync packet
- Function: generateTimePacket(stepSize)
- Size: 21
- Head/Tail: c2
- Fields:
  - [1] year % 100
  - [2] month zero based (Jan=0)
  - [3] day
  - [4] hour (24h)
  - [5] minute
  - [6] second
  - [9] step size

## Name packet
- Function: generateNamePacket(name)
- Size: 21
- Head/Tail: b1
- Allowed chars: a-z A-Z 0-9 and space % ( ) , - . / : @ |
- Behavior:
  - Keep up to 18 bytes payload
  - If sanitized size reaches 19, trim last 3 bytes then append ...
  - If empty after sanitize, fallback to Everyone
  - [19] stores floor((18 - writtenLen) * 7 / 2)

## Health packet
- Function: generateHealthPacket(spO2, heartRate)
- Size: 21
- Head/Tail: e4
- Fields:
  - [1] SpO2 integer part
  - [2] SpO2 first decimal digit
  - [3] HR integer

## Alarm packet
- Function: generateAlarmPacket(res)
- Size: 21
- Head/Tail: d3
- If res == null:
  - [1] = 250
- Else:
  - [4] = hour
  - [5] = minute
  - [7] = repeat mask
  - [8] = repeat mask == 0 ? 1 : 0
