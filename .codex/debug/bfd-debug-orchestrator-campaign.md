# BFD Debug Orchestrator Campaign

## 结论
- 会话目录: logs/debug/orchestrator/2026-03-08_164820
- 生成时间: 2026-03-08T16:48:30+08:00
- HardFault 记录数: 0
- RTT 总状态: PASS
- RTT 必选状态: PASS
- RTT 附加状态: WARN

## RTT 摘要
- rtt_base | capture=boot | role=advisory | channel=0 | status=WARN | mode=dual | signal=dual_fallback_no_payload | logs/debug/orchestrator/2026-03-08_164820/rtt_base.log
- rtt_final | capture=boot | role=required | channel=0 | status=PASS | mode=dual | signal=log_init | logs/debug/orchestrator/2026-03-08_164820/rtt_final.log
- rtt_s1 | capture=diag | role=required | channel=1 | status=PASS | mode=quick | signal=live_scenario_log | logs/debug/orchestrator/2026-03-08_164820/rtt_s1.log
- RTT 附加告警: rtt_base

## 关键证据路径
- logs/debug/orchestrator/2026-03-08_164820/flash_base.log
- logs/debug/orchestrator/2026-03-08_164820/inject_s1.log
- logs/debug/orchestrator/2026-03-08_164820/rtt_base.log
- logs/debug/orchestrator/2026-03-08_164820/rtt_final.log
- logs/debug/orchestrator/2026-03-08_164820/rtt_s1.log
- logs/debug/orchestrator/2026-03-08_164820/summary.log

## 下一步
- 对重复 signature 优先复用 error-evolution 中已有修复手册。
- 若 boot dual 仍偶发空载荷，优先检查 channel 0 attach/reset 时序与原始 raw 日志。
