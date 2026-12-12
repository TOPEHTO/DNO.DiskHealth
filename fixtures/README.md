# Test data

All fixtures are synthetic, authored for DNO.DiskHealth. They describe no real device and contain no personal identifiers. They validate parsing and presentation, not hardware compatibility.


`usb-no-smart.json` and `scsi.json` are synthetic fixtures added in 0.2.0.
They demonstrate unsupported SMART and SAS/SCSI counters, not real device compatibility.

SCSI self-test keys follow smartmontools scsiprint.cpp (`scsi_self_test_0`,
`scsi_self_test_status`), not an invented log/table wrapper. Field references:
https://github.com/smartmontools/smartmontools/blob/main/src/scsiprint.cpp
https://github.com/smartmontools/smartmontools/blob/main/src/nvmeprint.cpp
