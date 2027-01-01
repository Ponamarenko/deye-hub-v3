# Simulator Metrics (AGENTS.md M2)

Generated from `Lsw5Simulator::load_default_scenarios()`.

| Scenario | Request Len | Response Len | Seq Match | Notes |
|----------|-------------|--------------|-----------|-------|
| status_query | 27 | 27 | yes |  |
| register_read | 27 | 27 | yes |  |
| fast_1 | 27 | 27 | yes | rapid |
| fast_2 | 27 | 27 | yes | rapid |
| fast_3 | 27 | 27 | yes | rapid |
| slow | 27 | 27 | yes | delayed |
| stale_seq | 27 | 27 | no | stale seq |
| backlog_1 | 27 | 27 | yes | queued request |
| backlog_2 | 27 | 27 | yes | queued request |
| silent | 27 | 0 | yes | no response |
| truncated | 27 | 24 | yes | truncated frame |
| no_seq_echo | 27 | 27 | no | seq not echoed |

Total scenarios: 12
