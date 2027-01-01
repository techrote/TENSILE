# G8 - authored elastic material study (2027-01-01)

Exact frozen predecessor #12: d0b06b4ebfb56412576ecb431962780dddd3a9e7. Successor reservation: schedumerger/next-p12-d0b06b4ebfb5. No predecessor changes.

The split Rebound recipe now optionally declares `spring_stiffness` (100,000 to 1,600,000 in the native material parameter, default 400,000 and omitted from canonical old recipes). This changes the actual material-0 tension-bank link stiffness only, not solver constants, score or target geometry. The option supports meaningful material-oriented puzzle authorship, separate from the old connectivity masks. Default presets preserve the previous value. The author may load either example with `tensile-play --recipe examples/tensile/rebound-elastic-soft.tensile` or the stiff counterpart, modify the recipe, and retry using existing split controls. Both retain 7,920 grains, 49,334 linked elements and all 550 original stock identities; B has no local springs and no commanded B actuator.

## Actual evidence

DevRig CUDA SM75 native normal (non-recipe-only) changed press source compiled with MSVC 19.44 and linked against the retained CUDA, scene and fatal objects; matching source Git objects verified against predecessor checkout before reuse. The unchanged native diagnostic ran each changed material with the same 65% A draw and zero B actuator, comparing connected and disconnected. GPU lease held for just each diagnostic. This is CLI native simulation evidence, not interactive GDI play or CTest execution.

| Authored stiffness | Coupler | A/B excursion (m) | A/B stock in catcher | Fuses / seams | Bad particles |
|---|---|---|---|---|---|
| 200000 | none | 1.145723 / 0.000001 | 275 / 0 | 176 / 404 | 0 |
| 200000 | 16 intact | 0.578785 / 0.141373 | 275 / 0 | 336 / 407 | 0 |
| 800000 | none | 0.581261 / 0.000001 | 275 / 0 | 176 / 404 | 0 |
| 800000 | 16 intact | 0.583491 / 0.093349 | 275 / 0 | 336 / 408 | 0 |

Both matched pairs exit 0; every case remained Missed, conserved both original stocks, reset exact authored positions and IDs, and kept intended couplers intact. The two material values demonstrably alter the physical response but neither improved on the preceding default material's B excursion (0.704672 m) or recovered B. This is a genuine new material authoring capability and a useful counterexample to simply increasing/decreasing stiffness; it is **not a solved G7 recovery**. A separate exploratory passive-B-spring / 90% A input variant was also negative and was not shipped. Final recipe display names distinguish soft and stiff; only the name changed from the two executed numeric recipes. The tested numeric range endpoints are 200000 and 800000; other accepted authoring values remain unqualified experimentally.

Exact native binary SHA256 6ed4992ec409d3b65f754606e01d1d7758c9ba2eb5838687510707d8da45aaa8. Stiff log SHA256 51012dce5c4d7256d647e4334fe0fa9b5e7c5d441006019297e92f2c00bde196; soft log 4c2a93ebc3095fd0142db1c0542ad5212f5d13be716c4876c06daeb06b84f71. Empty stderr both. No new simulation solver code and no changes to scoring or accepted predecessor definitions.

CPU production recipe/scene contract built and ran on DevRig using MSVC, exit 0 (all retained contracts plus new material variants). Checks: exact positions/radii, phases, identities, physical link endpoints/rest/material/weaker/order, color groups, non-spring material stiffness/break values, real changed material-0 stiffness, encoded roundtrip, default omitted syntax, seven invalid-field negatives, rejected old shared-mode material mutation. Host log SHA256 966879b9fb72af3cf648d859c61d45b9242ef103837574a996e4058bb61a4d92. Initial host compile found a local variable collision and was fixed before the successful run. Two additional native CTest registrations call the tested diagnostic; CMake/CTest discovery and Win32 UI qualification were not run at this wake.

Next: a substantially different coupled mechanism or independent player-authorable puzzle primitive, with real native custody evidence. Do not repeatedly replay the unchanged G7 case or relax its objective.
