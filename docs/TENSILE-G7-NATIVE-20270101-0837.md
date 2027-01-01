# G6/G7 actual native layout and cross-bank motion qualification

Exact draft #12 base `c7e770c76b9f2a14a36d59c2bdbbd9e4a7c0ddb4`. Fresh lean scoped source checkout on DevRig; direct Git tree hashes for sim.h and scene.cpp confirmed exact. Existing older solver objects were not exact, so native SM75 CUDA sim.cu and MSVC 19.44 scene, fatal, press, witness and GDI source rebuilt from current source. Initial link failed only because direct console linker omitted user32; relink succeeded. No foreground, no unrelated workload edits; actual CUDA and hidden native GDI used the ordinary existing shared GPU lease, released afterward.

## Actual native CUDA comparator (both exit 0)

```
layout control=0 masks=63/63 links=49366 centers=-1.50/1.65 held=1 result=3 A/B=275/275 fuses=336 seams=808 peaks=31.679/2.952 dwell=20 bad=0
layout control=1 masks=63/0 links=49318 centers=-1.50/1.65 held=1 result=5 A/B=275/0 fuses=176 seams=404 peaks=31.679/1.262 dwell=0 bad=0
coupler connected=0 links=0 intact=0 held=1 strain_max=0.000000 ram_excursion_A/B=0.612895/0.000001 end_A/B=-0.32973/-0.48625 result=5 caught=275/0 fuses=176 seams=404 bad=0
coupler connected=1 links=8 intact=8 held=1 strain_max=0.009306 ram_excursion_A/B=0.887409/0.539471 end_A/B=-0.05492/-0.96859 result=5 caught=210/0 fuses=336 seams=525 bad=0
coupler motion contrast PASS (not a stock-recovery claim)
```

Full authored G6 layout physically seats all 550 original stock with 20-tick dwell. B-disabled matched arm preserves all stock and recovers A275/B0. G7 B-only spring mask remains zero and B actuator stays undriven in both arms. Connected eight actual elastic links remain intact, with maximum observed absolute strain 0.009306; B ram X excursion rises from effectively zero (0.000001 m) to 0.539471 m. This demonstrates real cross-bank mechanical motion in this virtual solver, **not** full recovery: A recovered 210 versus 275 disconnected; B recovered none in either arm. No exact energy integration or monotonic transfer claim. All stock identities preserved, zero bad particles, exact reset.

The new comparator regression checks the exact authored fixtures, with conservative B excursion contrast bounds and full-layout stock outcomes. Arbitrary alternate authored masks are diagnostic only and do not inherit the positive envelope. Two native CTest registrations added after actual native success. No paid hosted CI, no merge, no production tuning. CLI witness binary SHA256 `66ada8c64984784994254aab88972ec9c6994492cfb274617861523d8f75d954`, qualified layout log SHA256 `42883653523ff6d7213969678752b403fc30b4a6e3a2d1846a1e2e12001ff9ee`, coupler log SHA256 `5a5288993593c1289653e3608675a7188a977607adce0d45358c0daaa1bee548`.

## GDI qualification note

Hidden actual authored view run displayed both grip rings, distinct 48/0 spring banks and eight teal actual intact cross links in the native initial capture; held and result captures also generated, native mover B excursion 0.511483 m; A240/B0, all eight couplers intact, no bad particles. Ordinary keyboard input differs slightly from staged diagnostic targets, so result count is not claimed identical to CLI. View witness initially incorrectly checked frame telemetry at initial/reset before sampling, corrected to exact scene links + actual broken mask. Final corrected witness compiled but shared GPU remained busy on subsequent lease attempts, so it is separately retained pending execution and is **not registered** in this native-only checkpoint. The actual visible readout was `COUPLER 8/8` at initial and final. No native foreground or Windows interactive play claim. Actual capture SHA256s `12fd5f11e82d6b0dff72eb1eba120632c781b7ef3b0e9e7e28aba04fdb4c61ff`, `f15aff317d60edf8409ddb0bc4c07937b6b72631823a8cad8d7e634864a3e197`, `f6c1489d049baa38571d26c39e3b608e859442c4a6c93455113256111c940c9b`; raw captures retained privately.

Next: qualify corrected GDI witness once shared lease available and promote only after pass; investigate alternate geometry for actual reception rather than repeated preload. Preserve G6 positive/negative and G7 motion distinction. No arbitrary change to score, stock thresholds, material or solver.
