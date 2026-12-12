# Duo dex133: startup gate and empty Hunter Art frames

APK: 0.11.1-duo.133, versionCode 1111. Network compatibility remains 0.11.1.

Before the local player exists, the companion displays a waiting screen rather than saved equipment or empty battle controls. Two consecutive native local-player samples open the gate once a save snapshot is available. The gate remains open during transient area loads. A fresh companion session waits again. Save read failures offer a retry button.

Hunter mode always draws three separate framed art slots, including unequipped slots. Empty slots remain inert. Prowler mode continues to use its support controls. Four-row geometry and uniform gaps are unchanged.

Validation: startup Java state regression, battle layout regression, and native HUD geometry/touch regression passed. APK signature verified. Installed on Duo with all 12 save files unchanged by SHA256. Actual startup waiting screen captured on device. Existing decoration-advice work is preserved separately in the working tree.
