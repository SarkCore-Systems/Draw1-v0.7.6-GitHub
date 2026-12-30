# Risk Register — Draw1 v0.7.0

| ID | Risk | Impact | Mitigation | Owner/status |
|---|---|---|---|---|
| R-01 | Memory estimate diverges from actual allocation due to implicit sharing or plugin decode buffers | Crash or lost work | Conservative logical accounting, decode bounds, preflight, low-memory fault tests | Engineering; open |
| R-02 | Budget prevents high-resolution workflows | Users cannot create/open expected canvases | Measure representative workloads; expose clear limits; tune only from evidence | Karl + engineering; open |
| R-03 | Undo eviction order removes valuable history | User cannot undo | Never evict until prospective operation succeeds; explicit byte budget tests | Engineering; design mitigation |
| R-04 | Malicious ORA archive causes traversal, decompression bomb or memory exhaustion | File overwrite or process exhaustion | Safe extraction API, entry/path/expanded-size limits, malformed archive corpus | Security reviewer; open |
| R-05 | ORA subset conversion changes appearance | Artwork differs after exchange | Supported-field matrix, warning/stop for unsupported blend modes, round-trip fixtures | Product owner; open |
| R-06 | Selection clipping differs between paint, smudge, fill and transforms | Unexpected pixels outside selection | Core-level mask contract and per-operation edge tests | Engineering; open |
| R-07 | Recovery replacement is not atomic on a target filesystem | Loss of recovery file after power failure | QSaveFile/platform checks, retain previous generation, fault injection | Engineering; open |
| R-08 | Latest Qt/toolchain introduces regressions or unavailable modules | Build failure/platform regressions | Pin chosen versions in CI; update deliberately with compatibility test | Build owner; open |
| R-09 | macOS target lacks build and real hardware verification | Incorrect compatibility claims | Keep macOS status unverified until target build and smoke evidence; Android is outside v0.7.0 scope | Release owner; accepted limitation |
| R-10 | Scope expansion into tiled painting delays stability work | Schedule and quality degradation | Keep tiled rewrite/threaded painting out of scope; change control requires approval | Karl; controlled |

No risk is accepted for release yet. Owners and review dates are assigned at design freeze.
