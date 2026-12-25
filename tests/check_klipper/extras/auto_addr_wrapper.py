# Addresses of the devices on the RS-485 bus
#
# Creality's own addition to Klipper, published by them under Klipper's licence.
#
# Cut on 2026-12-22 from klippy/extras/auto_addr_wrapper.py of https://github.com/CrealityOfficial/K2_Series_Klipper at
# 2a6fb6d0d4c7985203d96a34beda3361c81df6b8: only what the modules and scenarios call, unchanged but for the line marked
# as ours.
#
# This file may be distributed under the terms of the GNU GPLv3 license.
from dataclasses import dataclass
from typing import List, Union

PACK_HEAD = 0xF7
POLY = 0x07
STATUS_OK = 0x00
DEV_TYPE_MB = 1
DEV_TYPE_CFS_PRO = 10  # ours: firmware 1.1.8.0 added it

@dataclass
class DataPackage:
    head: int
    slave_addr: int
    length: int
    status: int
    function_code: int
    data: List[Union[int, float]]
    crc: int

@dataclass
class AddrManager:
    addr: int
    uniid: List[int]
    mapped: int
    online: int
    acked: int
    lost_cnt: int
    mode: int

addr_manager_table_mb = [
    AddrManager(0x01, [0x00], 0, 0, 0, 0, 0),
    AddrManager(0x02, [0x00], 0, 0, 0, 0, 0),
    AddrManager(0x03, [0x00], 0, 0, 0, 0, 0),
    AddrManager(0x04, [0x00], 0, 0, 0, 0, 0),
]

class AutoAddrWrapper:
    def crc8_cal(self, data, len):
        crc = 0
        for i in range(len):
            crc ^= data[i]
            for j in range(8):
                if crc & 0x80:
                    crc = (crc << 1) ^ POLY
                else:
                    crc <<= 1
                crc &= 0xFF
        return crc

    def cal_pack_crc(self, package):
        crc_buff = [package.length, package.status, package.function_code]
        crc_buff += package.data
        return self.crc8_cal(crc_buff, len(crc_buff))

    def data_pack(self, slave_addr, cmd, data):
        _len = len(data)
        package = DataPackage(PACK_HEAD, slave_addr, _len + 3, STATUS_OK, cmd, data, 0x00)
        package.crc = self.cal_pack_crc(package)
        return package
