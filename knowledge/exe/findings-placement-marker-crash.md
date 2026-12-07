---
summary: Crash al levantar un objeto del catálogo en modo Comprar (marcador de colocación, 0x4f0335): qué función es, de dónde sale el puntero nulo y la corrida que falta para decidir la causa
tier: draft
last_verified: 2026-12-01
review_by: 2027-03-01
sources:
  - publisher: Sims2EP9.exe (rld-s2mg, SHA-256 94ca5098…) analizado con Ghidra en sims2-mac/re/
---

# Crash del marcador de colocación (modo Comprar)

## Síntoma
<!-- tags: topic=binary-translation; platform=macos; concern=stability; keywords=sims2, crash, 0x4f0335, placementMarkerRoot, objectPlacementIconGood, modo comprar -->
- Al entrar a un solar (comunitario en la corrida observada) y hacer clic para levantar un objeto del catálogo, el juego muere con `Read fault in MOV 0x8B EIP=0x4f0335 EA=0x0` (`edi=0`, `ebx=0`, `esi=4`). 2026-12-01
- Todo este camino de código no había corrido nunca antes (no estaba en la cobertura), así que corre interpretado. Probablemente falla en cualquier lote al levantar el primer objeto, no solo en los comunitarios. 2026-12-01

## Qué hace el código
<!-- tags: topic=binary-translation; platform=windows; concern=stability; keywords=placementMarkerRoot, vtable, SecuROM VM, cTSSGSystem, CRES -->
- La función real empieza en `0x4f02de` (Ghidra la parte y muestra `FUN_004f02e8`). La llama solo `0x4f0f49`, slot `+0x158` de las vtables `0x11e5a78`, `0x11e2f18` y `0x11e3128`: es el marcador de colocación del modo Comprar (`placementMarkerRoot`). 2026-12-01
- Recorre el vector `[this+0x114]` de pares {icono Good, icono Bad} y llama `+0x74(0xa, j==sel)` en cada uno sin revisar nulos. En el crash el vector tenía 4 pares y el lector `0x4f028c` devolvió 0 para el icono Good. 2026-12-01
- El lector salta por SecuROM (`jmp [0x1ebc7c4]` → `0x2fa000c`) y devuelve `vec[2i+j]` dentro de rango: el par guardado ya contenía un nulo. 2026-12-01
- Solo `0x4f4273` llena el vector: pide `objectPlacementIconGood` y `objectPlacementIconBad` a `0x4ede02`, que llama a `cTSSGSystem` (`+0x5c` = `0xb26100`); este agrega `_cres` al nombre y arma la clave con `0xe74110`. El constructor del par, `push_back`, `erase` y `clear` corren dentro de la VM de SecuROM (`0x15539e0`). 2026-12-01
- El recurso existe: CRES (tipo `0xE519C933`, grupo `0x1C0532FA`), instancia `0xff21a5c4`/`0x5323744b` para Good, en `Double Deluxe/Base/TSData/Res/Sims3D/Objects05.package`; el resto del modelo está en `Objects02..06`. Los datos no faltan. 2026-12-01

## Candidatos y corrida pendiente
<!-- tags: topic=binary-translation; platform=macos; concern=debugging; keywords=MACKY_TRACE_EIP, MACKY_TRACE_LOCALS -->
- (1) `0xb26100` no devuelve el modelo (gestor de recursos o shim nuestro); (2) falla el cast `0xe7a970`; (3) la VM de SecuROM guarda mal el par (bug de nuestro CPU). 2026-12-01
- Corrida: `MACKY_TRACE_EIP=0x4ede43,0x4ede53,0x4f42ba,0x4f42c9,0x4f0326 MACKY_TRACE_LOCALS=8`, entrar a modo Comprar y levantar un objeto. Si en `0x4ede43` el local `-0x10` es 0 → (1); si no, pero en `0x4ede53` `eax` es 0 → (2); si en `0x4f42ba` el par viene bien y en `0x4f0326` el slot `-0x18` es 0 → (3). Si sale (1), repetir con `--native-module none`. 2026-12-01
- Aparte: en la carga del lote salió una excepción C++ `short 6` de SimAntics (`[throw] type .F`, tiros desde `0x8ccafc`) que se atrapó; no relacionada en principio, pendiente de revisar. 2026-12-01
- Corrida con la traza (integ-s2e, 2026-12-01): **no se reprodujo**. Se levantaron objetos (192 pasadas por `0x4f0326`, 5 llenados del vector): en `0x4ede53` `eax` nunca fue 0, en `0x4f42ba` los pares llegaron completos y en `0x4f0326` el slot `-0x18` nunca fue 0. El crash original fue en un solar comunitario recién cargado, todo interpretado. Siguen abiertos (1)-(3); si vuelve a salir, repetir en el mismo solar con la misma traza. 2026-12-01
