# References

Bibliography retained from the supplied project. The standards and papers below provide background for the individual AQM mechanisms.

## Standards and guidance

1. B. Braden et al., “Recommendations on Queue Management and Congestion Avoidance in the Internet,” RFC 2309, Apr. 1998. https://www.rfc-editor.org/rfc/rfc2309
2. F. Baker and G. Fairhurst, “IETF Recommendations Regarding Active Queue Management,” BCP 197, RFC 7567, Jul. 2015. https://www.rfc-editor.org/rfc/rfc7567
3. K. Ramakrishnan, S. Floyd, and D. Black, “The Addition of Explicit Congestion Notification (ECN) to IP,” RFC 3168, Sep. 2001. https://www.rfc-editor.org/rfc/rfc3168
4. K. Nichols et al., “Controlled Delay Active Queue Management,” RFC 8289, Jan. 2018. https://www.rfc-editor.org/rfc/rfc8289
5. R. Pan et al., “Proportional Integral Controller Enhanced (PIE): A Lightweight Control Scheme to Address the Bufferbloat Problem,” RFC 8033, Feb. 2017. https://www.rfc-editor.org/rfc/rfc8033
6. T. Høiland-Jørgensen et al., “The Flow Queue CoDel Packet Scheduler and Active Queue Management Algorithm,” RFC 8290, Jan. 2018. https://www.rfc-editor.org/rfc/rfc8290

## Foundational and peer-reviewed work

7. S. Floyd and V. Jacobson, “Random Early Detection Gateways for Congestion Avoidance,” *IEEE/ACM Transactions on Networking*, 1(4), pp. 397–413, 1993. https://doi.org/10.1109/90.251892
8. S. Floyd, R. Gummadi, and S. Shenker, “Adaptive RED: An Algorithm for Increasing the Robustness of RED’s Active Queue Management,” technical report, Aug. 2001. https://www.icir.org/floyd/papers/adaptiveRed.pdf
9. W. Feng, D. Kandlur, D. Saha, and K. Shin, “The BLUE Active Queue Management Algorithms,” *IEEE/ACM Transactions on Networking*, 10(4), pp. 513–528, 2002; earlier version in NOSSDAV 2001. https://doi.org/10.1109/TNET.2002.801399
10. S. Athuraliya, V. H. Li, S. H. Low, and Q. Yin, “REM: Active Queue Management,” *IEEE Network*, 15(3), pp. 48–53, 2001. https://doi.org/10.1109/65.923940
11. S. S. Kunniyur and R. Srikant, “An Adaptive Virtual Queue (AVQ) Algorithm for Active Queue Management,” *IEEE/ACM Transactions on Networking*, 12(2), pp. 286–299, 2004. https://doi.org/10.1109/TNET.2004.826291
12. R. Pan, P. Natarajan, C. Piglione, M. S. Prabhu, V. Subramanian, F. Baker, and B. VerSteeg, “PIE: A Lightweight Control Scheme to Address the Bufferbloat Problem,” IEEE HPSR, 2013. https://doi.org/10.1109/HPSR.2013.6602305
13. L. S. Brakmo and L. L. Peterson, “TCP Vegas: End to End Congestion Avoidance on a Global Internet,” ACM SIGCOMM, pp. 24–35, 1994. https://doi.org/10.1145/190314.190317
14. C. V. Hollot, V. Misra, D. Towsley, and W.-B. Gong, “On Designing Improved Controllers for AQM Routers Supporting TCP Flows,” IEEE INFOCOM, 2001. https://doi.org/10.1109/INFCOM.2001.916670
15. C. V. Hollot, V. Misra, D. Towsley, and W.-B. Gong, “Analysis and Design of Controllers for AQM Routers Supporting TCP Flows,” *IEEE Transactions on Automatic Control*, 47(6), pp. 945–959, 2002. https://doi.org/10.1109/TAC.2002.1008360
16. R. Adams, “Active Queue Management: A Survey,” *IEEE Communications Surveys & Tutorials*, 15(3), pp. 1425–1476, 2013. https://doi.org/10.1109/SURV.2012.082212.00018

## How the references are used

| Design topic | Main evidence |
|---|---|
| AQM goals, deployment constraints, ECN | [1]–[6] |
| Queue EWMA and probabilistic early signaling | [7] |
| Slow parameter adaptation and bounded change | [8] |
| Loss/utilization event feedback | [9] |
| Joint rate/queue price signal | [10] |
| Rate mismatch and explicit stability study | [11] |
| Delay PI control, decay, burst allowance, update-rate separation | [5], [12] |
| Persistent sojourn-delay estimator | [4] |
| Flow isolation plus per-queue delay AQM | [6] |
| RTT baseline and delay-based early evidence | [13] |
| Feedback-delay and controller stability analysis | [14], [15] |
| Cross-algorithm taxonomy and limitations | [16] |

## Scope note

The AHCI-R equations in the companion documents are a proposed synthesis, not equations copied from these works. The references support individual principles—early marking, filtering, persistence, confidence in local measurements, rate mismatch, bounded adaptation, hysteresis, and feedback control. They do not establish AHCI-R’s superiority; that requires experiments.
