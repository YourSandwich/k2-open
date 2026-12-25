# CFS material boxes on the RS485 bus: box state, transport, flows and G-code (K2 Plus)
#
# Mirrors stock extras/box_wrapper.cpython-39.so of firmware 1.1.8.0 (the same file in 1.1.8.2; 1.1.7.0 has
# an older one), its bugs included (notes/box_wrapper.decode.md, notes/issues/box_wrapper.md,
# notes/protocol/box_wrapper.md).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import logging
import threading, chelper, math, struct
import json
import copy
import os
import numpy as np
from extras.auto_addr_wrapper import addr_manager_table_mb
from extras.base_info import base_dir
from enum import Enum, IntEnum
from gcode import ModuleCommandError
from util import partial, key_exists
from extras.auto_addr_wrapper import addr_manager_table_mb, DEV_TYPE_MB, DEV_TYPE_CFS_PRO

key_timeout = '!! {"code":"key831", "msg":"serial_485 communication timeout", "values": [%d]}'
key_params_err = '!! {"code":"key834", "msg":"params error, send data: %s", "values": []}'
key_extrude_err1 = '!! {"code":"key835", "msg":"extrude error, maybe it\'s blocked at the connections", "values": [%d, "%s"]}'
key_extrude_err2 = '!! {"code":"key836", "msg":"extrude error, maybe there\'s a blockage between the connections and the filament sensor", "values": [%d, "%s"]}'
key_extrude_err3 = '!! {"code":"key837", "msg":"extrude error, maybe there is a blockage between the filament sensor and the extrusion gear", "values": [%d, "%s"]}'
key_extrude_err4 = '!! {"code":"key838", "msg":"extrude error, through the connections but not extrude", "values": [%d, "%s"]}'
key_cut_err = '!! {"code":"key841", "msg":"cut error, cut sensor not detected, cutting not rebound", "values": []}'
key_filament_err = '!! {"code":"key839", "msg":"filament error, no filament detected at box extrude position", "values": [%d, "%s"]}'
key_state_err = '!! {"code":"key840", "msg":"box switch state error, check it\'s current action, addr: %d, cmd: 0x%x", "values": []}'
key_rfid_err = '!! {"code":"key843", "msg":"rfid is error, get rfid: %s", "values": [%d, "%s"]}'
key_joint_err = '!! {"code":"key844", "msg":"the pneumatic joint is abnormal and may collapse", "values": []}'
key_nozzle_blocked_err = '!! {"code":"key845", "msg":"the nozzle is blocked", "values": []}'
key_speed_err = '!! {"code":"key846", "msg":"empty printing, box speed is smaller than extruder", "values": []}'
key_enwind_err = '!! {"code":"key847", "msg":"empty printing, material enwind", "values": []}'
key_material_err = '!! {"code":"key848", "msg":"material err, may break at connections", "values": [%d, "%s"]}'
key_retrude_err1 = '!! {"code":"key849", "msg":"retrude error, failed to exit connections", "values": [%d, "%s"]}'
key_retrude_err2 = '!! {"code":"key850", "msg":"retrude error, unspecified retrude, multiple connections triggered, addr: %d", "values": []}'
key_retrude_err3 = '!! {"code":"key851", "msg":"retrude error, retrude but not trigger buffer empty limit", "values": []}'
key_sensor_err = '!! {"code":"key852", "msg":"check extruder filament sensor and box sensor state", "values": []}'
key_dry_and_humidity_err = '!! {"code":"key853", "msg":"humidity sensor error", "values": [%d]}'
key_cut_pos_err = '!! {"code":"key855", "msg":"cut position error", "values": [%.2f]}'
key_cutter_err = '!! {"code":"key856", "msg":"no cutter", "values": []}'
key_load_err = '!! {"code":"key857", "msg":"motor load error", "values": []}'
key_eeprom_err = '!! {"code":"key858", "msg":"errprom error", "values": [%d]}'
key_measuring_wheel_err = '!! {"code":"key859", "msg":"measuring wheel error", "values": [%d]}'
key_buffer_err = '!! {"code":"key860", "msg":"buffer error", "values": []}'
key_left_rfid_card_err = '!! {"code":"key861", "msg":"left rfid card error", "values": [%d]}'
key_right_rfid_card_err = '!! {"code":"key862", "msg":"right rfid card error", "values": [%d]}'
key_retrude_err4 = '!! {"code":"key863", "msg":"retrude error, retrude success but filament sensor is detected", "values": []}'
key_extrude_err5 = '!! {"code":"key864", "msg":"extrude error, extrude but not trigger buffer full limit", "values": []}'
key_retrude_err6 = '!! {"code":"key865", "msg":"retrude error, failed to exit connections", "values": [%d, "%s"]}'
key_slot_err = '!! {"code":"key890", "msg":"rfid slot", "values": [%d,%d,%d,%s]}'
key_dry_heating_timeout_err = '!! {"code":"key870", "msg":"dry error, heating timeout", "values":["%d","%s","%s"]}'
key_dry_over_temperature_err = '!! {"code":"key871", "msg":"dry error, over temperature", "values":["%d","%s","%s"]}'
key_dry_heater_component_failed_err = '!! {"code":"key872", "msg":"dry error, heater component failed", "values":[%d,"%s","%s"]}'
key_dry_ntc_sensor_fault_err = '!! {"code":"key873", "msg":"dry error, ntc sensor fault", "values":[%d,"%s","%s"]}'
key_dry_fan_fault_err = '!! {"code":"key874", "msg":"dry error, fan fault", "values":[%d,"%s","%s"]}'
key_dry_heater_ac_not_plugged_err = '!! {"code":"key875", "msg":"dry error, heater ac not plugged", "values":[%d]}'

class BoxProtol:
    class RetrudeStage(IntEnum):
        RETRUDE_STAGE_1 = 0
        RETRUDE_STAGE_2 = 1
        RETRUDE_STAGE_3 = 2
        RETRUDE_STAGE_4 = 1
        RETRUDE_STAGE_5 = 4
    class ExtrudeStage(IntEnum):
        EXTRUDE_STAGE_1 = 0
        EXTRUDE_STAGE_2 = 4
        EXTRUDE_STAGE_3 = 5
        EXTRUDE_STAGE_4 = 6
        EXTRUDE_STAGE_5 = 4
        EXTRUDE_STAGE_6 = 7
        EXTRUDE_STAGE_7 = 6
    START_ADDR = 1

class BoxError(ModuleCommandError):
    def handle_event(self, cls, monotonic):
        cls = getattr(cls, 'box_action', cls)
        if cls.box_save.last_err == self.message:
            logging.warning('the same err, last_err: %s', cls.box_save.last_err)
            return
        cls.box_save.last_err = self.message
        if any(k in self.message for k in ('key843', 'key853', 'key858', 'key859',
                                           'key860', 'key861', 'key862')):
            return
        if cls.box_save.move_z:
            cls.gcode.run_script_from_command('G91')
            cls.gcode.run_script_from_command('G0 Z-%.2f F600' % cls.box_save.move_z)
            cls.gcode.run_script_from_command('G90')
            cls.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
            cls.gcode.run_script_from_command('M400')
            cls.box_save.move_z = 0.0
        if cls.box_save.max_velocity:
            cls.gcode.respond_info('max_velocity = %s' % cls.box_save.max_velocity)
            cls.gcode.run_script_from_command('G0 F%.2f' % cls.box_save.max_velocity)
            cls.box_save.max_velocity = None
        if cls.box_save.max_accel:
            cls.gcode.respond_info('max_accel = %s' % cls.box_save.max_accel)
            cls.gcode.run_script_from_command('M204 S%d' % cls.box_save.max_accel)
            cls.box_save.max_accel = None
        if cls.box_save.speed_factor:
            cls.gcode.respond_info('speed_factor = %s' % cls.box_save.speed_factor)
            cls.gcode.run_script_from_command('M220 S%s' % cls.box_save.speed_factor)
            cls.box_save.speed_factor = None
        if cls.print_stats.state == 'paused':
            cls.gcode.run_script_from_command('M104 S140')
            cls.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
        if cls.print_stats.state == 'printing':
            if cls.gcode.printer.lookup_object('pause_resume').pause_start == False:
                cls.gcode.run_script_from_command('PAUSE')
            cls.gcode.run_script_from_command('M400')

class error(Exception):
    def __init__(self, msg, gcode, reactor, stats, box_save):
        if box_save.last_err == msg and 'key890' not in msg:
            logging.warning('the same err, last_err: %s', box_save.last_err)
            return
        logging.info(msg)
        self.gcode = gcode
        self.reactor = reactor
        self.gcode.respond_raw(msg)
        box_save.last_err = msg
        if 'key843' in msg or 'key853' in msg or 'key858' in msg or 'key859' in msg \
                or 'key860' in msg or 'key861' in msg or 'key862' in msg:
            return
        if box_save.move_z:
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 Z-%.2f F600' % box_save.move_z)
            self.gcode.run_script_from_command('G90')
            self.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
            self.gcode.run_script_from_command('M400')
            box_save.move_z = 0.0
        if box_save.max_velocity:
            self.gcode.respond_info('max_velocity = %s' % box_save.max_velocity)
            self.gcode.run_script_from_command('G0 F%.2f' % box_save.max_velocity)
            box_save.max_velocity = None
        if box_save.max_accel:
            self.gcode.respond_info('max_accel = %s' % box_save.max_accel)
            self.gcode.run_script_from_command('M204 S%d' % box_save.max_accel)
            box_save.max_accel = None
        if box_save.speed_factor:
            self.gcode.respond_info('speed_factor = %s' % box_save.speed_factor)
            self.gcode.run_script_from_command('M220 S%s' % box_save.speed_factor)
            box_save.speed_factor = None
        if stats == 'paused':
            self.gcode.run_script_from_command('M104 S140')
            self.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
        if stats == 'printing':
            if self.gcode.printer.lookup_object('pause_resume').pause_start == False:
                self.gcode.run_script_from_command('PAUSE')
            self.gcode.run_script_from_command('M400')

Box_cmd = {'CREATE_CONNECT': b'\x01', 'GET_RFID': b'\x02', 'GET_REMAIN_LEN': b'\x03',
           'SET_BOX_MODE': b'\x04', 'GET_BUFFER_STATE': b'\x05',
           'CTRL_MATERIAL_MOTOR_ACTION': b'\x06', 'CTRL_CONNECTION_MOTOR_ACTION': b'\x07',
           'GET_FILAMENT_SENSOR_STATE': b'\x08', 'GET_FILAMENT_AND_BUFFER_STATE': b'\x08',
           'SET_MOTOR_SPEED': b'\x09', 'GET_BOX_STATE': b'\x0a', 'GET_BOX_MODE': b'\x0c',
           'SET_PRE_LOADING': b'\x0d', 'MEASURING_WHEEL': b'\x0e', 'TIGHTEN_UP_ENABLE': b'\x0f',
           'EXTRUDE_PROCESS': b'\x10', 'RETRUDE_PROCESS': b'\x11',
           'EXTRUDE_PROCESS_MODEL2': b'\x13', 'GET_VERSION_SN': b'\x14',
           'GET_HARDWARE_STATUS': b'\x15', 'COMMUNICATION_TEST': b'\x55',
           'SET_DRY_MODE': b'\x18', 'GET_DRY_MODE': b'\x19', 'PAUSE_DRY': b'\x1a',
           'CONTINUE_DRY': b'\x1b'}
TIMEOUT_SHORT_TIME = 2
TIMEOUT_LONG_TIME = 150
TIMEOUT_LONGER_TIME = 300
TIMEOUT_MAX = 3600
cmd_timeout = {'CREATE_CONNECT': TIMEOUT_SHORT_TIME, 'GET_RFID': TIMEOUT_SHORT_TIME,
               'GET_REMAIN_LEN': TIMEOUT_SHORT_TIME, 'SET_BOX_MODE': TIMEOUT_SHORT_TIME,
               'GET_BUFFER_STATE': TIMEOUT_SHORT_TIME,
               'CTRL_MATERIAL_MOTOR_ACTION': TIMEOUT_SHORT_TIME,
               'CTRL_CONNECTION_MOTOR_ACTION': TIMEOUT_SHORT_TIME,
               'GET_FILAMENT_SENSOR_STATE': TIMEOUT_SHORT_TIME,
               'GET_FILAMENT_AND_BUFFER_STATE': TIMEOUT_SHORT_TIME,
               'SET_MOTOR_SPEED': TIMEOUT_SHORT_TIME, 'GET_BOX_STATE': TIMEOUT_MAX,
               'GET_BOX_MODE': TIMEOUT_SHORT_TIME, 'SET_PRE_LOADING': TIMEOUT_LONGER_TIME,
               'MEASURING_WHEEL': TIMEOUT_SHORT_TIME, 'EXTRUDE_PROCESS': 15,
               'RETRUDE_PROCESS': TIMEOUT_LONG_TIME, 'EXTRUDE_PROCESS_MODEL2': TIMEOUT_LONG_TIME,
               'GET_VERSION_SN': TIMEOUT_SHORT_TIME, 'GET_HARDWARE_STATUS': TIMEOUT_SHORT_TIME,
               'TIGHTEN_UP_ENABLE': TIMEOUT_SHORT_TIME, 'SET_DRY_MODE': TIMEOUT_SHORT_TIME,
               'GET_DRY_MODE': TIMEOUT_SHORT_TIME, 'PAUSE_DRY': TIMEOUT_MAX,
               'CONTINUE_DRY': TIMEOUT_MAX}
Material_str_to_num = {'A': 1, 'B': 2, 'C': 4, 'D': 8}
state = {'OK': 0, 'PARAMS_ERR': 1, 'CRC_ERR': 2, 'STATE_ERR': 3, 'LENGTH_ERR': 4,
         'EXTRUDE_ERR1': 5, 'EXTRUDE_ERR4': 8, 'EXTRUDE_ERR5': 9, 'EXTRUDE_ERR6': 10,
         'EXTRUDE_ERR7': 11, 'EXTRUDE_ERR8': 12, 'EXTRUDE_ERR9': 14, 'EXTRUDE_ERR10': 13,
         'RETRUDE_ERR1': 19, 'RETRUDE_ERR2': 20, 'RETRUDE_ERR3': 21, 'RETRUDE_ERR4': 22,
         'RETRUDE_ERR5': 23, 'RETRUDE_ERR6': 25, 'RETRUDE_ERR7': 26, 'MOTOR_LOAD_ERR': 34,
         'UPDATE_STATE': 48, 'FILAMENT_ERR': 80, 'SPEED_ERR': 81, 'ENWIND_ERR': 82}
mode = {'IDLE': '0', 'PRELOADING': '1', 'PRINTING': '2', 'WRAPPERING': '3', 'ERR': '4',
        'TEST': '5'}
HEAD_POS = 0
ADDR_POS = 1
LEN_POS = 2
STATE_POS = 3
CMD_POS = 4
DATA_POS = 5

class ParseData:
    def __init__(self):
        pass
    def parse_uint16_num_to_byte(self, data):
        high_byte = (data >> 8) & 0xff
        low_byte = data & 0xff
        byte_string = bytes([high_byte, low_byte])
        return byte_string
    def get_box_status(self, msg):
        from collections import namedtuple
        BoxStatus = namedtuple('BoxStatus', [
            'temperature', 'dry_and_humidity', 'jam_status', 'mode', 'photoelectric_status',
            'rfid_scrap_status', 'ac_connected', 'left_humidity_fan_on', 'right_humidity_fan_on',
            'temp_left', 'humidity_left', 'fault_left', 'temp_right', 'humidity_right',
            'fault_right'])
        raw_temp_main = msg[DATA_POS]
        temperature = raw_temp_main if raw_temp_main < 128 else raw_temp_main - 256
        dry_and_humidity = msg[DATA_POS + 1]
        if dry_and_humidity > 100:
            logging.warning(f'Invalid humidity value: {dry_and_humidity}, set to 0')
        jam_status = msg[DATA_POS + 2]
        mode = msg[DATA_POS + 3]
        photoelectric_status = msg[DATA_POS + 4]
        rfid_scrap_status = msg[DATA_POS + 5]
        ac_status = msg[DATA_POS + 6]
        ac_connected = ac_status & 1
        left_humidity_fan_on = (ac_status >> 2) & 1
        right_humidity_fan_on = (ac_status >> 3) & 1
        raw_temp_left = msg[DATA_POS + 7]
        temp_left = raw_temp_left if raw_temp_left < 128 else raw_temp_left - 256
        temp_left_valid = raw_temp_left != 128
        humidity_left = msg[DATA_POS + 8]
        humidity_left_valid = humidity_left != 255
        fault_left = msg[DATA_POS + 9]
        raw_temp_right = msg[DATA_POS + 10]
        temp_right = raw_temp_right if raw_temp_right < 128 else raw_temp_right - 256
        humidity_right = msg[DATA_POS + 11]
        humidity_right_valid = humidity_right != 255
        fault_right = msg[DATA_POS + 12]
        result = BoxStatus(temperature=str(temperature), dry_and_humidity=str(dry_and_humidity),
                           jam_status=jam_status, mode=str(mode),
                           photoelectric_status=photoelectric_status,
                           rfid_scrap_status=rfid_scrap_status, ac_connected=ac_connected,
                           left_humidity_fan_on=left_humidity_fan_on,
                           right_humidity_fan_on=right_humidity_fan_on,
                           temp_left=temp_left if temp_left_valid else None,
                           humidity_left=humidity_left if humidity_left_valid else None,
                           fault_left=fault_left, temp_right=temp_right,
                           humidity_right=humidity_right if humidity_right_valid else None,
                           fault_right=fault_right)
        logging.info(f'get_box_status: {result}')
        return result
    def parse_num_string_to_byte(self, data):
        byte_string = bytes([int(c) for c in data])
        return byte_string
    def parse_num_to_byte(self, data):
        byte_string = bytes([data])
        return byte_string
    def get_key_from_value(self, dict, v):
        for key, value in dict.items():
            if value == v:
                return key
        return None
    def get_cmd_num(self, data_send, return_method):
        num_map_char = ['A', 'B', 'C', 'D']
        num_map_num = [1, 2, 3, 4]
        cmd_num = data_send[DATA_POS - 1]
        num = []
        for i in range(4):
            if cmd_num & (1 << i):
                if return_method == 'CHAR':
                    num.append(num_map_char[i])
                elif return_method == 'NUM':
                    num.append(num_map_num[i])
        return num
    def get_rfid(self, msg):
        num_map = ['A', 'B', 'C', 'D']
        length = msg[LEN_POS]
        data_pos = DATA_POS
        num = None
        ret = {}
        while data_pos < length + 2:
            rfid = []
            if chr(msg[data_pos]) == ':':
                num = chr(msg[data_pos - 1])
                head = data_pos + 1
                tail = None
                while chr(msg[data_pos]) != ';':
                    data_pos += 1
                    if data_pos > length + 2:
                        return None
                tail = data_pos
                rfid = ''.join(chr(byte) for byte in msg[head:tail])
                if num not in num_map:
                    continue
                ret[num] = rfid
            data_pos += 1
        logging.info('ret: %s' % ret)
        return ret
    def get_remain_len(self, data_send, msg):
        num_char = self.get_cmd_num(data_send, 'CHAR')
        num_num = self.get_cmd_num(data_send, 'NUM')
        data_msg = msg[DATA_POS:DATA_POS + 4]
        remain_len_values = []
        for i in num_num:
            remain_len_values.append(str(data_msg[i - 1]))
        remain_len = dict(zip(num_char, remain_len_values))
        return remain_len
    def get_measuring_wheel(self, data_send, msg):
        sub_cmd_msg = data_send[DATA_POS - 1]
        logging.info('sub_cmd_msg: %d' % sub_cmd_msg)
        if sub_cmd_msg == 1:
            data_hex = (msg[DATA_POS] << 24) + (msg[DATA_POS + 1] << 16) \
                + (msg[DATA_POS + 2] << 8) + msg[DATA_POS + 3]
            data = struct.unpack('<f', struct.pack('<I', data_hex))[0]
            logging.info('[get_measuring_wheel] data_hex: 0x%x, data:%s' % (data_hex, data))
            return data
        return 0

class BoxCfg:
    def __init__(self, config):
        self.bus = config.get('bus', None)
        if self.bus is None:
            raise error('the bus of box is not configured, it is the name of serial_485, such as [serial_485 serial485] and bus: serial485')
        self.has_extrude_pos = config.getint('has_extrude_pos', 0, minval=0)
        self.filament_sensor = config.get('filament_sensor', None)
        if self.has_extrude_pos != 1:
            self.has_extrude_pos = 0
        self.version = config.getint('version', default=0, minval=0, maxval=1)
        min_x = config.getsection('stepper_x').getfloat('position_min')
        max_x = config.getsection('stepper_x').getfloat('position_max')
        min_y = config.getsection('stepper_y').getfloat('position_min')
        max_y = config.getsection('stepper_y').getfloat('position_max')
        max_temp = config.getsection('extruder').getfloat('max_temp')
        velocity_max = config.getsection('printer').getfloat('max_velocity')
        self.box_extrude_retry_num = config.getint('box_extrude_retry_num', default=0, minval=0, maxval=5)
        self.extrude_err_auto_retry_set = config.getint('extrude_err_auto_retry_set', default=1, minval=0,
                                                        maxval=1)
        self.box_first_clean_length = config.getint('box_first_clean_length', default=90, minval=0,
                                                    maxval=600)
        self.box_need_clean_length = config.getint('box_need_clean_length', default=80, minval=0,
                                                   maxval=self.box_first_clean_length)
        self.box_need_clean_length_max = config.getint('box_need_clean_length_max', default=100, minval=0,
                                                       maxval=600)
        self.pre_cut_pos_x = config.getfloat('pre_cut_pos_x', default=0, minval=min_x, maxval=max_x)
        self.pre_cut_pos_y = config.getfloat('pre_cut_pos_y', default=0, minval=min_y, maxval=max_y)
        self.cut_pos_x = config.getfloat('cut_pos_x', default=-6.5, minval=min_x, maxval=max_x)
        self.pre_cut_cal_pos_x = config.getfloat('pre_cut_cal_pos_x', default=-5, minval=min_x, maxval=max_x)
        self.check_cut_pos_x_max = config.getfloat('check_cut_pos_x_max', default=-5, minval=min_x,
                                                   maxval=max_x)
        self.check_cut_pos_x_min = config.getfloat('check_cut_pos_x_min', default=-10, minval=min_x,
                                                   maxval=max_x)
        self.cut_pos_y = config.getfloat('cut_pos_y', default=0, minval=min_y, maxval=max_y)
        self.cut_velocity = config.getfloat('cut_velocity', default=6000, minval=1200, maxval=velocity_max * 60)
        self.cut_push_rod = config.getfloat('cut_push_rod', default=5.5)
        self.Tn_retrude = config.getfloat('Tn_retrude', default=-60, minval=-120, maxval=-1)
        self.Tn_retrude_velocity = config.getintlist('Tn_retrude_velocity', default=(360,))
        self.Tn_extrude_temp = config.getfloat('Tn_extrude_temp', default=220, minval=180, maxval=max_temp)
        self.nozzle_volume = config.getfloat('nozzle_volume', default=183, minval=0, maxval=300)
        self.max_temp_flush_times = config.getint('max_temp_flush_times', default=3, minval=0, maxval=10)
        self.diff_material_type_min_flush_len = config.getfloat('diff_material_type_min_flush_len', default=370,
                                                                minval=300, maxval=1000)
        self.flush_multiplier = config.getfloat('flush_multiplier', default=1, minval=0, maxval=10)
        self.flush_velocity_factor = config.getfloat('flush_velocity_factor', default=1.2, minval=1, maxval=5)
        self.Tn_extrude = config.getfloat('Tn_extrude', default=140, minval=0, maxval=200)
        self.Tn_extrude_percent = config.getintlist('Tn_extrude_percent', default=(1,))
        self.Tn_extrude_velocity = config.getintlist('Tn_extrude_velocity', default=(360,))
        if len(self.Tn_extrude_percent) != len(self.Tn_extrude_velocity):
            raise config.error('Tn_extrude_percent[%s] and Tn_extrude_velocity[%s] mismatch.'
                               % (self.Tn_extrude_percent, self.Tn_extrude_velocity))
        self.buffer_empty_len = config.getfloat('buffer_empty_len', default=30, minval=0, maxval=60)
        self.diff_length = config.getfloat('diff_length', default=-10, minval=-30, maxval=30)
        self.extrude_material_len_for_box = config.getfloat('extrude_material_len_for_box', default=3, minval=0,
                                                            maxval=60)
        self.extrude_material_len_for_extruder = config.getfloat('extrude_material_len_for_extruder', default=9,
                                                                 minval=0, maxval=60)
        self.extrude_material_velocity = config.getfloat('extrude_material_velocity', default=180)
        self.extrude_material_times = config.getint('extrude_material_times', default=6)
        self.max_tube_length = config.getint('max_tube_length', default=3000)
        self.clean_left_pos_x = 0
        self.clean_left_pos_y = 0
        self.clean_right_pos_x = 0
        self.clean_right_pos_y = 0
        self.clean_velocity = 0
        self.extrude_pos_x = 0
        self.extrude_pos_y = 0
        self.clean_pos_min_x = 0
        self.clean_pos_min_y = 0
        self.clean_pos_max_x = 0
        self.clean_pos_max_y = 0
        if self.has_extrude_pos == 1:
            logging.info('machine has extrude pos')
            self.clean_left_pos_x = config.getfloat('clean_left_pos_x', default=150, minval=min_x, maxval=max_x)
            self.clean_left_pos_y = config.getfloat('clean_left_pos_y', default=368, minval=min_y, maxval=max_y)
            self.clean_right_pos_x = config.getfloat('clean_right_pos_x', default=170, minval=min_x,
                                                     maxval=max_x)
            self.clean_right_pos_y = config.getfloat('clean_right_pos_y', default=368, minval=min_y,
                                                     maxval=max_y)
            self.clean_velocity = config.getfloat('clean_velocity', default=6000, minval=1200,
                                                  maxval=velocity_max * 60)
            self.extrude_pos_x = config.getfloat('extrude_pos_x', default=127, minval=min_x, maxval=max_x)
            self.extrude_pos_y = config.getfloat('extrude_pos_y', default=368, minval=min_y, maxval=max_y)
            self.clean_pos_min_x = config.getfloat('clean_pos_min_x', default=152, minval=min_x, maxval=max_x)
            self.clean_pos_min_y = config.getfloat('clean_pos_min_y', default=362, minval=min_y, maxval=max_y)
            self.clean_pos_max_x = config.getfloat('clean_pos_max_x', default=156, minval=min_x, maxval=max_x)
            self.clean_pos_max_y = config.getfloat('clean_pos_max_y', default=368, minval=min_y, maxval=max_y)
            self.clean_pos_left = config.getfloat('clean_pos_left_x', default=157, minval=min_x, maxval=max_x)
            self.clean_pos_right = config.getfloat('clean_pos_right_x', default=172, minval=min_x, maxval=max_x)
            self.clean_pos_middle_y = config.getfloat('clean_pos_middle_y', default=374, minval=min_y,
                                                      maxval=max_y)
            self.safe_pos_y = config.getfloat('safe_pos_y', default=350, minval=min_y, maxval=max_y)
            self.safe_pos_x = config.getfloat('safe_pos_x', default=205, minval=min_x, maxval=max_x)
            logging.info('self.clean_left_pos_x: %s' % self.clean_left_pos_x)
            logging.info('self.clean_left_pos_y: %s' % self.clean_left_pos_y)
            logging.info('self.clean_right_pos_x: %s' % self.clean_right_pos_x)
            logging.info('self.clean_right_pos_y: %s' % self.clean_right_pos_y)
            logging.info('self.clean_velocity: %s' % self.clean_velocity)
            logging.info('self.extrude_pos_x: %s' % self.extrude_pos_x)
            logging.info('self.extrude_pos_y: %s' % self.extrude_pos_y)
            logging.info('self.clean_pos_min_x: %s' % self.clean_pos_min_x)
            logging.info('self.clean_pos_min_y: %s' % self.clean_pos_min_y)
            logging.info('self.clean_pos_max_x: %s' % self.clean_pos_max_x)
            logging.info('self.clean_pos_max_y: %s' % self.clean_pos_max_y)
            logging.info('self.cut_pos_x: %s' % self.cut_pos_x)
            logging.info('self.cut_pos_y: %s' % self.cut_pos_y)

class BoxState:
    def __init__(self):
        self.Tnn_content = {}
        self.Tn_map = {}
        self.Tnn_map = {}
        self.Tn_data = {}
        self.data_parts = ['state', 'filament', 'temperature', 'dry_and_humidity', 'filament_detected',
                           'measuring_wheel', 'version', 'sn', 'mode', 'vender', 'remain_len', 'color_value',
                           'material_type', 'uuid', 'change_color_num', 'type', 'material_bin_status', 'ac',
                           'slot_rfid_scrap']
        self.data_upper_parts = ['filament', 'state', 'auto_refill', 'enable', 'filament_useup', 'same_material']
        self.Tn_inner_data = {}
        self.inner_data_parts = ['filament_sensor']
        self.inner_data_upper_parts = ['buffer']
        self.tn_save_data_path = os.path.join(base_dir, 'creality/userdata/box/tn_data.json')
        self.tn_save_data = None
        self.tn_save_data_parts = ['vender', 'remain_len', 'color_value', 'material_type', 'change_color_num']
        self.save_parts = ['base_data', 'last_cmd', 'enable', 'tnn_map', 'last_cmd']
        self.is_continue_print = False
        self.material_database = os.path.join(base_dir, 'creality/userdata/box/material_database.json')
        self.extrude_err = False
        self.resume_flag = False
        self.need_update_power_loss_info = True
        self.lock = threading.Lock()
        self.state_init()
    def generate_Tnn_content(self):
        for i in range(1, 5):
            for j in ('A', 'B', 'C', 'D'):
                cmd = 'T' + str(i) + j
                data = {'addr': i, 'num': j}
                self.Tnn_content[cmd] = data
    def generate_Tn_map(self):
        Tnn_list = []
        for i in ('1', '2', '3', '4'):
            for j in ('A', 'B', 'C', 'D'):
                Tnn = 'T' + i + j
                Tnn_list.append(Tnn)
        for i in range(16):
            Tnn = 'T' + str(i)
            self.Tn_map[Tnn] = Tnn_list[i]
    def generate_Tnn_map(self):
        Tnn_list = []
        for i in ('1', '2', '3', '4'):
            for j in ('A', 'B', 'C', 'D'):
                Tnn = 'T' + i + j
                Tnn_list.append(Tnn)
        for i in range(16):
            self.Tnn_map[Tnn_list[i]] = Tnn_list[i]
    def generate_Tn_data(self):
        self.Tn_data['filament'] = 1
        self.Tn_data['state'] = 'None'
        self.Tn_data['auto_refill'] = 1
        self.Tn_data['enable'] = 1
        self.Tn_data['filament_useup'] = 1
        self.Tn_data['same_material'] = []
        self.Tn_data['map'] = self.Tnn_map
        for i in range(1, 5):
            Tn = 'T' + str(i)
            self.Tn_data[Tn] = {}
            for j in range(len(self.data_parts)):
                if self.data_parts[j] == 'vender' or self.data_parts[j] == 'remain_len' \
                        or self.data_parts[j] == 'color_value' or self.data_parts[j] == 'material_type' \
                        or self.data_parts[j] == 'change_color_num':
                    self.Tn_data[Tn][self.data_parts[j]] = []
                    for k in range(4):
                        self.Tn_data[Tn][self.data_parts[j]].append('-1')
                elif self.data_parts[j] == 'state':
                    self.Tn_data[Tn][self.data_parts[j]] = 'None'
                elif self.data_parts[j] == 'version':
                    self.Tn_data[Tn][self.data_parts[j]] = '-1'
                elif self.data_parts[j] == 'sn':
                    self.Tn_data[Tn][self.data_parts[j]] = '-1'
                elif self.data_parts[j] == 'mode':
                    self.Tn_data[Tn][self.data_parts[j]] = '-1'
                elif self.data_parts[j] == 'type':
                    self.Tn_data[Tn][self.data_parts[j]] = 'None'
                elif self.data_parts[j] == 'ac':
                    self.Tn_data[Tn][self.data_parts[j]] = 0
                elif self.data_parts[j] == 'material_bin_status':
                    self.Tn_data[Tn][self.data_parts[j]] = [
                        {'num': 1, 'target_temp': 0, 'temperature': 0, 'dry_and_humidity': 0, 'total_time': 0,
                         'left_time': 0, 'mode': 0, 'auto_dry_enable': 1, 'auto_humidity_enable': 1,
                         'progress': 0, 'reason': 0, 'humidity_fan_on': 0},
                        {'num': 2, 'target_temp': 0, 'temperature': 0, 'dry_and_humidity': 0, 'total_time': 0,
                         'left_time': 0, 'mode': 0, 'auto_dry_enable': 1, 'auto_humidity_enable': 1,
                         'progress': 0, 'reason': 0, 'humidity_fan_on': 0}]
                else:
                    self.Tn_data[Tn][self.data_parts[j]] = 'None'
    def sync_tn_data(self, tn, material_status):
        for i in range(4):
            if material_status & (1 << i):
                if self.tn_save_data[tn]['vender'][i] == '-1':
                    self.Tn_data[tn]['vender'][i] = 'unknown'
                    if self.tn_save_data[tn]['color_value'][i] != '-1':
                        self.Tn_data[tn]['color_value'][i] = self.tn_save_data[tn]['color_value'][i]
                        self.Tn_data[tn]['material_type'][i] = self.tn_save_data[tn]['material_type'][i]
                else:
                    self.Tn_data[tn]['vender'][i] = self.tn_save_data[tn]['vender'][i]
                    self.Tn_data[tn]['remain_len'][i] = self.tn_save_data[tn]['remain_len'][i]
                    self.Tn_data[tn]['color_value'][i] = self.tn_save_data[tn]['color_value'][i]
                    self.Tn_data[tn]['material_type'][i] = self.tn_save_data[tn]['material_type'][i]
                    self.Tn_data[tn]['change_color_num'][i] = \
                        self.tn_save_data[tn].setdefault('change_color_num', [-1, -1, -1, -1])[i]
            else:
                self.Tn_data[tn]['vender'][i] = 'none'
    def generate_Tn_inner_data(self):
        for i in range(1, 5):
            Tn = 'T' + str(i)
            self.Tn_inner_data['buffer'] = None
            self.Tn_inner_data[Tn] = {}
            for j in range(len(self.inner_data_parts)):
                if self.inner_data_parts[j] == 'filament_sensor':
                    self.Tn_inner_data[Tn]['filament_sensor'] = {}
                    self.Tn_inner_data[Tn]['filament_sensor']['material'] = 0
                    self.Tn_inner_data[Tn]['filament_sensor']['connections'] = 0
                elif self.inner_data_parts[j] == 'vender' or self.inner_data_parts[j] == 'remain_len':
                    self.Tn_inner_data[Tn][self.inner_data_parts[j]] = []
                    for k in range(4):
                        self.Tn_inner_data[Tn][self.inner_data_parts[j]].append('-1')
    def state_init(self):
        self.generate_Tnn_content()
        self.generate_Tn_map()
        self.generate_Tnn_map()
        self.generate_Tn_data()
        self.generate_Tn_inner_data()
        data = {}
        if os.path.exists(self.tn_save_data_path):
            try:
                with open(self.tn_save_data_path, 'r') as file:
                    data = json.load(file)
            except Exception as err:
                logging.error(err)
            if data and 'base_data' in data and key_exists(data, 'change_color_num'):
                self.tn_save_data = data.get('base_data', {})
                return
        self.tn_save_data = self.generate_tn_save_data()
        data['base_data'] = self.tn_save_data
        try:
            with open(self.tn_save_data_path, 'w') as file:
                json.dump(data, file)
        except Exception as err:
            logging.error(err)
    def modify_Tn_data(self, addr, data, part, num=None, uppart=None, cmd=False):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if uppart is not None and uppart in self.data_upper_parts:
            self.Tn_data[uppart] = data
            return
        if addr < 1 or addr > 4:
            logging.warning('addr[%d] is not in range(0~3)' % addr)
            return
        Tn = 'T' + str(addr)
        if part not in self.data_parts:
            logging.warning('change Tn data error, has no part')
            return
        if part == 'vender' or part == 'remain_len' or part == 'color_value' or part == 'material_type' \
                or part == 'change_color_num':
            if num not in num_map:
                logging.warning('change data[%s], but do not has num' % part)
                return
            self.Tn_data[Tn][part][num_map[num]] = data
            if data != 'none':
                self.modify_tn_save_data(addr, data, part, num)
                if cmd is True:
                    self.update_tn_save_data('base_data', save=True)
        else:
            self.Tn_data[Tn][part] = data
    def get_Tn_data(self, addr, part, num=None, uppart=None, log=True):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if uppart is not None and uppart in self.data_upper_parts:
            if uppart != 'state':
                if log:
                    logging.info('Tn_data[%s]: %s' % (uppart, self.Tn_data[uppart]))
            return self.Tn_data[uppart]
        if part not in self.data_parts:
            if log:
                logging.warning('get Tn data error, has no part')
            return None
        if addr < 1 or addr > 4:
            if log:
                logging.warning('addr[%d] is not in range(0~3)' % addr)
            return None
        Tn = 'T' + str(addr)
        if part == 'vender' or part == 'remain_len':
            if num not in num_map:
                if log:
                    logging.warning('change data[%s], but do not has num' % part)
                return None
            if log:
                logging.info('Tn_data[%s][%s][%s]: %s'
                             % (Tn, part, num_map[num], self.Tn_data[Tn][part][num_map[num]]))
            return self.Tn_data[Tn][part][num_map[num]]
        elif part == 'color_value' or part == 'material_type' or part == 'change_color_num':
            if num not in num_map:
                if log:
                    logging.warning('change data[%s], but do not has num' % part)
                return None
            if log:
                logging.info('Tn_data[%s][%s][%s]: %s'
                             % (Tn, part, num_map[num], self.Tn_data[Tn][part][num_map[num]]))
            return self.Tn_data[Tn][part][num_map[num]]
        elif part != 'state':
            if log:
                logging.info('Tn_data[%s][%s]: %s' % (Tn, part, self.Tn_data[Tn][part]))
        return self.Tn_data[Tn][part]
    def modify_Tn_inner_data(self, addr, data, part, num=None, subpart=None, uppart=None):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if uppart is not None and uppart in self.inner_data_upper_parts:
            self.Tn_inner_data[uppart] = data
            logging.info('Tn_inner_data[%s] = %s' % (uppart, data))
            return
        if addr < 1 or addr > 4:
            logging.warning('addr[%d] is not in range(0~3)' % addr)
            return
        Tn = 'T' + str(addr)
        if part not in self.inner_data_parts:
            logging.warning('change Tn inner data error, has no part(%s)' % part)
            return
        if part == 'filament_sensor':
            subparts = ['material', 'connections']
            if subpart not in subparts:
                logging.warning('subpart error, %s is not in range: %s' % (subpart, subparts))
                return
            self.Tn_inner_data[Tn][part][subpart] = data
    def get_Tn_inner_data(self, addr, part, num=None, subpart=None, uppart=None):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if uppart is not None and uppart in self.inner_data_upper_parts:
            logging.info('Tn_inner_data[%s]: %s' % (uppart, self.Tn_inner_data[uppart]))
            return self.Tn_inner_data[uppart]
        if addr < 1 or addr > 4:
            logging.warning('addr[%d] is not in range(0~3)' % addr)
            return None
        Tn = 'T' + str(addr)
        if part not in self.inner_data_parts:
            logging.warning('get Tn inner data error, has no part')
            return None
        if part == 'filament_sensor':
            subparts = ['material', 'connections']
            if subpart not in subparts:
                logging.warning('subpart error, %s is not in range: %s' % (subpart, subparts))
                return None
            logging.info('Tn_inner_data[%s][%s][%s]: %s' % (Tn, part, subpart, self.Tn_inner_data[Tn][part][subpart]))
            return self.Tn_inner_data[Tn][part][subpart]
    def get_Tnn_map(self):
        return self.Tnn_map
    def get_Tnn_content(self, tnn):
        return self.Tnn_content[tnn]
    def update_same_material_list(self):
        index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
        self.Tn_data['same_material'] = []
        same_material_list = self.Tn_data['same_material']
        ignore_ops = ['-1', 'none', 'unknown']
        for Tnn, value in self.Tnn_content.items():
            type = self.get_Tn_data(value['addr'], 'material_type', value['num'])
            color = self.get_Tn_data(value['addr'], 'color_value', value['num'])
            vender = self.get_Tn_data(value['addr'], 'vender', value['num'])
            if vender == 'none' or vender == '-1' or type in ignore_ops or color in ignore_ops:
                continue
            if vender == 'unknown' and type == '' and color == '':
                continue
            diff_flag = True
            for i in range(len(same_material_list)):
                if same_material_list[i][index_map['material_type']] == type \
                        and same_material_list[i][index_map['color_value']].lower() == color.lower():
                    if Tnn not in same_material_list[i][index_map['tnn']]:
                        same_material_list[i][index_map['tnn']].append(Tnn)
                        diff_flag = False
                        break
            if diff_flag:
                name = ''
                get_type = type[1:6]
                logging.info('material type id: %s' % get_type)
                try:
                    if os.path.exists(self.material_database):
                        with open(self.material_database, 'r') as file:
                            data = json.load(file)
                            material_list = data.get('result', {}).get('list', [])
                            for i in range(len(material_list)):
                                material_id = material_list[i].get('base', {}).get('id', None)
                                meterial_type = material_list[i].get('base', {}).get('meterialType', None)
                                if material_id is not None and meterial_type is not None \
                                        and material_id == get_type:
                                    name = meterial_type
                                    break
                except Exception as err:
                    logging.error('material database get material name: %s' % err)
                same_material_list.append([type, color, [Tnn], name])
    def generate_tn_save_data(self):
        tnn_rfid = {}
        for i in range(1, 5):
            Tn = 'T' + str(i)
            tnn_rfid[Tn] = {}
            for part in self.tn_save_data_parts:
                tnn_rfid[Tn][part] = []
                for k in range(4):
                    tnn_rfid[Tn][part].append('-1')
        return tnn_rfid
    def update_tn_save_data(self, part, enable=None, tnn_map=None, last_cmd=None, save=False):
        if part not in self.save_parts:
            logging.warning('part[%s] is invalid' % part)
            return
        data = {}
        try:
            with self.lock:
                with open(self.tn_save_data_path, 'r') as file:
                    data = json.load(file)
        except Exception as err:
            logging.error(err)
        if part == 'base_data':
            data['base_data'] = self.tn_save_data
        elif part == 'last_cmd':
            data['last_cmd'] = last_cmd
        elif part == 'enable':
            data['enable'] = enable
        elif part == 'tnn_map':
            data['tnn_map'] = tnn_map
        logging.info('part: %s, enable: %s, tnn_map: %s, last_cmd: %s, data: %s'
                     % (part, enable, tnn_map, last_cmd, data))
        if save:
            logging.info('save data: %s' % str(data))
            try:
                with self.lock:
                    with open(self.tn_save_data_path, 'w') as file:
                        json.dump(data, file)
            except Exception as err:
                logging.error(err)
    def modify_tn_save_data(self, addr, data, part, num):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if addr < 1 or addr > 4:
            logging.warning('addr[%d] is not in range(0~3)' % addr)
            return
        Tn = 'T' + str(addr)
        if part not in self.tn_save_data_parts:
            logging.warning('change tn save data error, has no part(%s)' % part)
            return
        self.tn_save_data[Tn][part][num_map[num]] = data
    def get_tn_save_data(self, addr, part, num):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if addr < 1 or addr > 4:
            logging.warning('addr[%d] is not in range(0~3)' % addr)
            return None
        Tn = 'T' + str(addr)
        if part not in self.tn_save_data_parts:
            logging.warning('get Tn inner data error, has no part')
            return None
        return self.tn_save_data[Tn][part][num_map[num]]
    def get_box_mode(self, addr):
        return self.get_Tn_data(addr, 'mode')
    def e_err_set(self):
        self.extrude_err = True
    def clear_e_err(self):
        self.extrude_err = False
    def clear_color_count(self):
        [self.Tn_data[f'T{i}'].update({'change_color_num': [-1] * len(self.Tn_data[f'T{i}']['change_color_num'])})
         for i in range(1, 5) if self.Tn_data[f'T{i}'].get('change_color_num')]

class BoxSave:
    def __init__(self, config):
        self.last_cmd = None
        self.last_cmd_tmp = None
        self.config = config
        self.gcode = config.get_printer().lookup_object('gcode')
        self.fan0_last_value = None
        self.fan2_last_value = None
        self.output_pin_fan0 = None
        self.output_pin_fan2 = None
        self.move_z = 0.0
        self.max_velocity = None
        self.max_accel = None
        self.speed_factor = None
        self.error = None
        self.error_list = ['cut_err', 'retrude_err', 'box_extrude_err', 'extruder_extrude_err', 'state_err',
                           'filament_err', 'empty_print', 'flush_err', 'print_end_err', 'e_err_cut_err',
                           'z_err_extrusion_all_materials_err', 'macro_extrusion_all_materials_err',
                           'print_end_move_to_cut_err', 'e_err_tn_extrude_err']
        self.macro_error_list = ['macro_cut_err', 'macro_retrude_err', 'macro_box_extrude_err',
                                 'macro_extruder_extrude_err', 'macro_flush_err']
        self.cr_break_err_list = ['cr_break_ending_flush_err', 'cr_break_cut_err', 'cr_break_retrude_err',
                                  'cr_break_box_extrude_err', 'cr_break_extruder_extrude_err', 'cr_break_flush_err']
        self.error_tnn = {'last_tnn': None, 'tnn': None, 'addr': None, 'vtnn': None}
        self.error_next_macro = []
        self.last_err = None
        self.preloading_en = None
        self.preloading_poweron = None
        self.material_auto_refill_flag = False
        self.box_filament_err = False
        self.resume_tnn = None
    def save_fan(self):
        if self.output_pin_fan0 is not None:
            if self.fan0_last_value is None:
                self.fan0_last_value = self.output_pin_fan0.last_value * self.output_pin_fan0.scale
            self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=0.0')
        if self.output_pin_fan2 is not None:
            if self.output_pin_fan2 is not None and self.fan2_last_value is None:
                self.fan2_last_value = self.output_pin_fan2.last_value * self.output_pin_fan2.scale
            self.gcode.run_script_from_command('SET_PIN PIN=fan2 VALUE=0.0')
    def restore_fan(self):
        if self.output_pin_fan0 is not None:
            if self.fan0_last_value is not None:
                self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % self.fan0_last_value)
            self.fan0_last_value = None
        if self.output_pin_fan2 is not None:
            if self.fan2_last_value is not None:
                self.gcode.run_script_from_command('SET_PIN PIN=fan2 VALUE=%.2f' % self.fan2_last_value)
            self.fan2_last_value = None
    def save_printer_accel(self, velocity, accel, speed_factor):
        self.max_velocity = velocity
        self.max_accel = accel
        self.speed_factor = speed_factor * 6000
        self.gcode.run_script_from_command('M220 S100')
    def restore_printer_accel(self):
        if self.max_velocity and self.max_accel:
            self.gcode.run_script_from_command('G0 F%.2f' % self.max_velocity)
            self.gcode.run_script_from_command('M204 S%d' % self.max_accel)
            self.gcode.run_script_from_command('M220 S%s' % self.speed_factor)
            self.max_velocity = None
            self.max_accel = None
            self.speed_factor = None
    def recode_err(self, err, last_tnn=None, tnn=None, addr=None, vtnn=None,
                   filament_sensor_enable=True):
        if err not in self.error_list and err not in self.macro_error_list \
                and err not in self.cr_break_err_list:
            logging.warning('err[%s] not in error_list[%s]' % (err, self.error_list))
            return
        if self.error is None:
            self.error = err
            if last_tnn:
                self.error_tnn['last_tnn'] = last_tnn
            if tnn:
                self.error_tnn['tnn'] = tnn
            if addr:
                self.error_tnn['addr'] = addr
            if vtnn:
                self.error_tnn['vtnn'] = vtnn
            if err not in self.macro_error_list:
                if tnn:
                    self.save_resume_tnn(tnn)
            logging.info('error: %s, last_tnn: %s, tnn: %s, addr: %s' % (err, last_tnn, tnn, addr))
            if err == 'filament_err' and filament_sensor_enable:
                self.gcode.run_script_from_command(
                    'SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
        else:
            logging.warning('generate new error[%s], last error[%s] do not clear'
                            % (err, self.error))
    def clear_err(self):
        self.error = None
        self.last_err = None
        self.error_next_macro = []
        self.save_err_tnn()
    def get_err(self):
        return self.error
    def save_err_tnn(self, last_tnn=None, tnn=None, addr=None, vtnn=None):
        self.error_tnn['last_tnn'] = last_tnn
        self.error_tnn['tnn'] = tnn
        self.error_tnn['addr'] = addr
        self.error_tnn['vtnn'] = vtnn
        logging.info('last_tnn: %s, tnn: %s, addr: %s, vtnn: %s' % (last_tnn, tnn, addr, vtnn))
    def find_objs(self):
        try:
            self.output_pin_fan0 = self.config.get_printer().lookup_object('output_pin fan0')
        except Exception as err:
            self.output_pin_fan0 = None
            logging.info("[box] do not define 'output_pin fan0'")
    def save_resume_tnn(self, tnn):
        self.resume_tnn = tnn
    def clear_resume_tnn(self):
        self.resume_tnn = None

class CutSensor:
    def __init__(self, config, switch_pin):
        self.printer = config.get_printer()
        buttons = self.printer.load_object(config, 'buttons')
        self.gcode = config.get_printer().lookup_object('gcode')
        self.switch_pin = switch_pin
        self.cut_present = False
        self.cut_return_failed = 0
        self.cut_succeed_num = 0
        self.cut_release_failed = 0
        self.cut_release_succeed = 0
        if self.switch_pin:
            buttons.register_buttons([self.switch_pin], self._button_handler)
        else:
            self.gcode.respond_info("[box] do not define 'switch_pin' for cutting")
    def _button_handler(self, eventtime, state):
        if state == self.cut_present:
            return
        self.cut_present = state
        if state:
            self.printer.send_event('v_sd:update_cut_used')
    def state(self):
        if self.cut_present:
            self.gcode.respond_info('[box] cut sensor detected')
            return True
        else:
            self.gcode.respond_info('[box] cut sensor not detected')
            return False

class DryRunInfo:
    def __init__(self, num, dry_auto_left=1, dry_auto_right=1, humidity_auto_left=0,
                 humidity_auto_right=0, keep_temp=None, keep_dry_time=30,
                 keep_dry_and_humidity=35, keep_dry_bin_list=None, is_running=False,
                 running_mode=None):
        self.num = num
        self.is_running = False
        self.running_mode = [0, 0]
        self.error_happened = [0, 0]
        self.dry_auto_left = dry_auto_left
        self.dry_auto_right = dry_auto_right
        self.humidity_auto_left = humidity_auto_left
        self.humidity_auto_right = humidity_auto_right
        self.keep_temp = keep_temp
        self.keep_dry_time = keep_dry_time
        self.keep_dry_and_humidity = keep_dry_and_humidity
        self.keep_dry_bin_list = keep_dry_bin_list if keep_dry_bin_list is not None else []
    def to_dict(self):
        return {'num': self.num, 'is_running': self.is_running,
                'dry_auto_left': self.dry_auto_left, 'dry_auto_right': self.dry_auto_right,
                'humidity_auto_left': self.humidity_auto_left,
                'humidity_auto_right': self.humidity_auto_right, 'keep_temp': self.keep_temp,
                'keep_dry_time': self.keep_dry_time,
                'keep_dry_and_humidity': self.keep_dry_and_humidity,
                'keep_dry_bin_list': self.keep_dry_bin_list}
    def __repr__(self):
        return (f'DryRunInfo(num={self.num}, is_running:{self.is_running}, '
                f'dry_auto_left={self.dry_auto_left}, dry_auto_right={self.dry_auto_right}, '
                f'humidity_auto_left={self.humidity_auto_left}, '
                f'humidity_auto_right={self.humidity_auto_right}, '
                f'keep_temp={self.keep_temp}, keep_dry_time={self.keep_dry_time}, '
                f'keep_dry_and_humidity={self.keep_dry_and_humidity}, '
                f'keep_dry_bin_list={self.keep_dry_bin_list}), running_mode={self.running_mode}')

BOX_NUM_POS = 1
MATERIAL_NUM_POS = 2
CMD_POS = 4

class BoxAction:
    def __init__(self, config, box_state):
        self.config = config
        self.printer = self.config.get_printer()
        self.reactor = self.printer.get_reactor()
        self.gcode = config.get_printer().lookup_object('gcode')
        self.box_save = BoxSave(config)
        self.parse = ParseData()
        self.boxcfg = BoxCfg(config)
        switch_pin = config.get('switch_pin', None)
        self.cut = CutSensor(config, switch_pin)
        self.box_state = box_state
        self.toolhead = None
        self.gcode_move = None
        self._serial = None
        self.filament_switch_sensor = None
        self.print_stats = None
        self.is_shutdown = True
        self.is_use_ending_material = False
        self.dry_running_info = [DryRunInfo(num) for num in '1234']
        self.dry_status = None
        self.interval_minutes = 20
        self.check_minutes = 0
        self.printer.register_event_handler('klippy:shutdown', self._handle_shutdown)
        self.printer.register_event_handler('klippy:ready', self._handle_ready)
        self.flushing_sign = os.path.join(base_dir, 'creality/userdata/config/flushing_sign')
        self.material_database = os.path.join(base_dir, 'creality/userdata/box/material_database.json')
        self.dry_record_file = os.path.join(base_dir, 'creality/userdata/box/box_heater.json')
        self.ffi_main, self.ffi_lib = chelper.get_ffi()
        self.scv = self.ffi_main.new('rgb_t *')
        self.tcv = self.ffi_main.new('rgb_t *')
        self.extrude_process_ret_state = None
        self.filament_sensor_enable = False
        self.heart_process_enable = [True, True, True, True]
        self.extrude_tnn = None
        self.Tn_action_flag = False
        self.extrude_process_stage7_flag = False
        self.extrude_process_stage7_ret = {'ret': None, 'extrude_process_ret_state': None}
        self.printer.register_event_handler('box:extrude_process_stage7', self.extrude_process_stage7)
        self.remain_material = None
        self.test = None
        for addr in range(1, 5):
            for num in range(1, 16):
                setattr(self, 'auto_get_rfid_addr' + str(addr) + '_num' + str(num),
                        self.generate_auto_get_rfid_func(addr, num))
    def extrude_process_stage7(self):
        if self.filament_sensor_enable is False:
            return
        Tnn_content = self.box_state.get_Tnn_content(self.extrude_tnn)
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E5 F60')
        self.gcode.run_script_from_command('G90')
        ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=6)
        self.extrude_process_stage7_ret = {'ret': ret,
                                           'extrude_process_ret_state': self.extrude_process_ret_state}
        self.extrude_process_stage7_flag = True
        logging.info('extrude_process_stage7 tnn: %s' % self.extrude_tnn)
    def enable_filament_sensor(self):
        self.filament_sensor_enable = True
    def disable_filament_sensor(self):
        self.filament_sensor_enable = False
    def enable_heart_process(self, tnn):
        addr = int(tnn[1]) - 1
        self.heart_process_enable[addr] = True
    def disable_heart_process(self, tnn):
        addr = int(tnn[1]) - 1
        self.heart_process_enable[addr] = False
    def _handle_shutdown(self):
        self.is_shutdown = True
    def _handle_ready(self):
        self.is_shutdown = False
    def has_flushing_sign(self):
        if os.path.exists(self.flushing_sign):
            os.remove(self.flushing_sign)
            return True
        return False
    def set_flushing_sign(self):
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('SET_LIMITS')
        self.gcode.run_script_from_command('M400')
    def reset_flushing_sign(self):
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('RESTORE_LIMITS')
        self.gcode.run_script_from_command('M400')
    def find_objs(self):
        self.toolhead = self.printer.lookup_object('toolhead')
        self.gcode_move = self.printer.lookup_object('gcode_move', None)
        self._serial = self.printer.lookup_object('serial_485 ' + 'serial485')
        self.print_stats = self.printer.lookup_object('print_stats')
        if self.boxcfg.filament_sensor is not None:
            self.filament_switch_sensor = self.printer.lookup_object('filament_switch_sensor '
                                                                     + self.boxcfg.filament_sensor)
        self.remain_material = self.printer.lookup_object('filament_rack').remain_material
    def update_same_material_list(self, eventtime):
        self.box_state.update_same_material_list()
    def update_tn_save_data(self, eventtime):
        self.box_state.update_tn_save_data('base_data', save=True)
    def set_cool_temp(self):
        if self.print_stats.state == 'paused':
            if self.toolhead.extruder.get_heater().target_temp >= self.toolhead.extruder.get_heater().min_extrude_temp:
                self.gcode.run_script_from_command(
                    'SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=hotend_temp VALUE=%s'
                    % self.toolhead.extruder.get_heater().target_temp)
            self.gcode.run_script_from_command('M104 S140')
        elif self.print_stats.state == 'printing':
            logging.warning('unknown action')
        else:
            self.gcode.run_script_from_command('M104 S0')
    def check_speed_and_extrude(self, extrude, velocity, wait=True):
        if self.box_state.extrude_err:
            return False
        logging.info('check_and_extrude extrude: %s, velocity: %s' % (extrude, velocity))
        self.gcode.run_script_from_command(f'G91\n G0 F{velocity} \n M400\n G0 E{extrude:.2f}\n G90')
        if wait:
            self.gcode.run_script_from_command('M400')
        if self.box_state.extrude_err:
            return False
        return True
    def check_and_extrude(self, extrude, velocity, wait=True):
        if self.box_state.extrude_err:
            return False
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E%.2f F%.2f' % (extrude, velocity))
        self.gcode.run_script_from_command('G90')
        if wait:
            self.gcode.run_script_from_command('M400')
        if self.box_state.extrude_err:
            return False
        return True
    def check_flush_temp_and_extrude(self, length, index, temp, max_temp, velocity, max_temp_flush=False):
        velocity_factor = 1
        if index == 0:
            if max_temp_flush:
                self.quickly_wait_heating(max_temp - 5)
                self.gcode.run_script_from_command('M104 S%.2f' % max_temp)
                logging.info('set target max temp')
        if max_temp_flush:
            if index < self.boxcfg.max_temp_flush_times:
                velocity_factor = self.boxcfg.flush_velocity_factor
            elif index == self.boxcfg.max_temp_flush_times:
                self.gcode.run_script_from_command('M104 S%.2f' % temp)
                logging.info('restore target temp')
            else:
                velocity_factor = 1
            logging.info(f'restore velocity_factor={velocity_factor}')
            for portion, factor in ((0.2, 1), (0.8, velocity_factor)):
                logging.info(f'restore velocity={velocity[0] * factor}')
                ret = self.check_speed_and_extrude(length * portion, velocity[0] * factor)
                if ret is False:
                    return False
        else:
            ret = self.check_and_extrude(length, velocity[0])
            if ret is False:
                return False
    def get_slot_mask(self, slots):
        slot_map = {'A': 1, 'B': 2, 'C': 4, 'D': 8}
        mask = 0
        for slot in slots:
            mask |= slot_map.get(slot, 0)
        return mask
    def check_preloading_scrap_slot(self, addr, preloading_slots):
        preloading_mask = self.get_slot_mask(preloading_slots)
        slot_rfid_scrap = self.box_state.get_Tn_data(addr, 'slot_rfid_scrap')
        try:
            slot_rfid_scrap_mask = int(slot_rfid_scrap, 0) if isinstance(slot_rfid_scrap, str) \
                else int(slot_rfid_scrap)
        except (TypeError, ValueError):
            logging.warning('GET_RFID slot_rfid_scrap is unavailable, addr: %s, value: %s'
                            % (addr, slot_rfid_scrap))
            slot_rfid_scrap_mask = 0
        logging.info('GET_RFID preloading_slots: %s, preloading_mask: 0x%x, slot_rfid_scrap_mask: 0x%x'
                     % (preloading_slots, preloading_mask, slot_rfid_scrap_mask))
        if preloading_mask and slot_rfid_scrap_mask & preloading_mask:
            error(key_slot_err % (addr, preloading_mask, slot_rfid_scrap_mask, preloading_slots),
                  self.gcode, self.reactor, self.print_stats.state, self.box_save)
    def generate_check_preloading_scrap_slot_func(self, addr, preloading_slots):
        preloading_slots = list(preloading_slots)
        def function(eventtime):
            self.reactor.pause(eventtime + 8.0)
            self.check_preloading_scrap_slot(addr, preloading_slots)
        return function
    def process_msg(self, data_send, msg):
        cmd = self.parse.get_key_from_value(Box_cmd, self.parse.parse_num_to_byte(msg[CMD_POS]))
        logging.info('cmd: %s' % cmd)
        if cmd is None:
            logging.warning('ret cmd is none')
            return
        if cmd == 'GET_RFID':
            rfid = self.parse.get_rfid(msg)
            for key, value in rfid.items():
                ret = self.rfid_check(value)
                if ret is False:
                    error(key_rfid_err % (value, msg[ADDR_POS], key), self.gcode, self.reactor,
                          self.print_stats.state, self.box_save)
                    vender = self.box_state.get_tn_save_data(msg[ADDR_POS], 'vender', key)
                    if vender == 'unknown':
                        self.box_state.modify_Tn_data(msg[ADDR_POS], vender, 'vender', key)
                        color_value = self.box_state.get_tn_save_data(msg[ADDR_POS], 'color_value', key)
                        if color_value != 'unknown' and color_value != '-1':
                            self.box_state.modify_Tn_data(msg[ADDR_POS], color_value, 'color_value', key)
                            material_type = self.box_state.get_tn_save_data(msg[ADDR_POS], 'material_type', key)
                            self.box_state.modify_Tn_data(msg[ADDR_POS], material_type, 'material_type', key)
                    else:
                        self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'vender', key)
                        self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'color_value', key)
                        self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'material_type', key)
                else:
                    self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'vender', key)
                    if value != 'none':
                        self.box_state.modify_tn_save_data(msg[ADDR_POS], value, 'vender', key)
                    if value != 'unknown' and value != 'none':
                        self.box_state.modify_Tn_data(msg[ADDR_POS], value[17:24], 'color_value', key)
                        self.box_state.modify_tn_save_data(msg[ADDR_POS], value[17:24], 'color_value', key)
                        self.box_state.modify_Tn_data(msg[ADDR_POS], value[11:17], 'material_type', key)
                        self.box_state.modify_tn_save_data(msg[ADDR_POS], value[11:17], 'material_type', key)
                    elif value == 'none':
                        self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'color_value', key)
                        self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'material_type', key)
                    elif value == 'unknown':
                        if self.box_state.get_Tn_data(msg[ADDR_POS], 'color_value', key) == '-1':
                            color_value = self.box_state.get_tn_save_data(msg[ADDR_POS], 'color_value', key)
                            if color_value != 'unknown' and color_value != '-1':
                                self.box_state.modify_Tn_data(msg[ADDR_POS], color_value, 'color_value', key)
                                material_type = self.box_state.get_tn_save_data(msg[ADDR_POS], 'material_type', key)
                                self.box_state.modify_Tn_data(msg[ADDR_POS], material_type, 'material_type', key)
            self.reactor.register_callback(self.update_tn_save_data)
            self.reactor.register_callback(self.update_same_material_list)
            preloading_slots = self.parse.get_cmd_num(data_send, 'CHAR')
            if preloading_slots:
                check_func = self.generate_check_preloading_scrap_slot_func(msg[ADDR_POS], preloading_slots)
                self.reactor.register_callback(check_func)
        elif cmd == 'GET_REMAIN_LEN':
            remain_len = self.parse.get_remain_len(data_send, msg)
            for key, value in remain_len.items():
                if value == '255':
                    logging.info(f'GET_REMAIN_LEN value is 255, addr: {msg[ADDR_POS]}, key: {key}, '
                                 f'likely means the data is unavailable, skip updating')
                    continue
                self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'remain_len', key)
                self.box_state.modify_tn_save_data(msg[ADDR_POS], value, 'remain_len', key)
            self.reactor.register_callback(self.update_tn_save_data)
        elif cmd == 'MEASURING_WHEEL':
            measuring_wheel = self.parse.get_measuring_wheel(data_send, msg)
            logging.info('measuring_wheel = %d' % measuring_wheel)
            self.box_state.modify_Tn_data(msg[ADDR_POS], measuring_wheel, 'measuring_wheel')
        elif cmd == 'GET_FILAMENT_SENSOR_STATE':
            sensor_state = msg[DATA_POS]
            sensor_map = ['material', 'connections']
            self.box_state.modify_Tn_inner_data(msg[ADDR_POS], sensor_state, 'filament_sensor',
                                                subpart=sensor_map[data_send[DATA_POS - 1]])
        elif cmd == 'GET_VERSION_SN':
            version = '.'.join(chr(x) for x in msg[DATA_POS:DATA_POS + 3])
            sn = ''.join(chr(x) for x in msg[DATA_POS + 3:-1])
            self.box_state.modify_Tn_data(msg[ADDR_POS], version, 'version')
            self.box_state.modify_Tn_data(msg[ADDR_POS], sn, 'sn')
            logging.info('version: %s, sn: %s' % (version, sn))
        elif cmd == 'GET_BOX_STATE':
            addr = msg[ADDR_POS]
            box_type = self.box_state.get_Tn_data(addr, 'type')
            if box_type == 'CFS-Pro':
                tn_index = f'T{addr - BoxProtol.START_ADDR + 1}'
                status = self.parse.get_box_status(msg)
                self.dry_status = status
                addr = msg[ADDR_POS]
                self.box_state.modify_Tn_data(addr, status.temperature, 'temperature')
                self.box_state.modify_Tn_data(addr, status.dry_and_humidity, 'dry_and_humidity')
                self.box_state.modify_Tn_data(addr, status.mode, 'mode')
                self.box_state.modify_Tn_data(addr, status.ac_connected, 'ac')
                left_material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][0]
                right_material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][1]
                left_material_bin['temperature'] = status.temp_left
                left_material_bin['dry_and_humidity'] = status.humidity_left
                right_material_bin['temperature'] = status.temp_right
                right_material_bin['dry_and_humidity'] = status.humidity_right
                left_material_bin['humidity_fan_on'] = status.left_humidity_fan_on
                right_material_bin['humidity_fan_on'] = status.right_humidity_fan_on
                communication_addr = msg[ADDR_POS]
                self.box_state.Tn_data[tn_index]['material_bin_status'][0] = left_material_bin
                self.box_state.Tn_data[tn_index]['material_bin_status'][1] = right_material_bin
                if status.fault_left or status.fault_right:
                    base_addr = communication_addr - BoxProtol.START_ADDR + 1
                    fault_map = ((1, key_dry_heater_component_failed_err), (2, key_dry_fan_fault_err),
                                 (4, key_dry_ntc_sensor_fault_err), (8, key_dry_ntc_sensor_fault_err),
                                 (16, key_dry_over_temperature_err), (32, key_dry_heating_timeout_err))
                    bin_configs = ((self.dry_running_info[base_addr - 1].running_mode[0], status.fault_left, 'L'),
                                   (self.dry_running_info[base_addr - 1].running_mode[1], status.fault_right, 'R'))
                    for mode, fault_val, side in bin_configs:
                        if mode:
                            mode_str = 'ACTIVE' if mode == 1 else 'AUTO'
                            for bitmask, err_key in fault_map:
                                logging.info(f'check fault, addr: {communication_addr}, side: {side}, '
                                             f'mode: {mode_str}, bitmask: 0x{bitmask:x}, fault_val: 0x{fault_val:x}')
                                if fault_val & bitmask:
                                    logging.info(f'fault detected, addr: {communication_addr}, side: {side}, '
                                                 f'mode: {mode_str}, bitmask: 0x{bitmask:x}, '
                                                 f'fault_val: 0x{fault_val:x}')
                                    self.gcode.respond_raw(err_key % (base_addr, side, mode_str))
                                    if side == 'L':
                                        self.dry_running_info[base_addr - 1].error_happened[0] = 1
                                    else:
                                        self.dry_running_info[base_addr - 1].error_happened[1] = 1
                    self.dry_running_info[base_addr - 1].running_mode[0] = 0
                    self.dry_running_info[base_addr - 1].running_mode[1] = 0
                self.box_state.modify_Tn_data(msg[ADDR_POS], str(status.rfid_scrap_status), 'slot_rfid_scrap')
            else:
                temperature = msg[DATA_POS] if msg[DATA_POS] < 128 else msg[DATA_POS] - 256
                dry_and_humidity = msg[DATA_POS + 1] if msg[DATA_POS + 1] < 128 else msg[DATA_POS + 1] - 256
                if dry_and_humidity < 0 or dry_and_humidity > 100:
                    error(key_dry_and_humidity_err % dry_and_humidity, self.gcode, self.reactor,
                          self.print_stats.state, self.box_save)
                mode = msg[DATA_POS + 3]
                try:
                    slot_rfid_scrap = msg[DATA_POS + 5]
                except Exception as e:
                    logging.warning(f'GET_BOX_STATE parse slot_rfid_scrap failed, set default value 0, error: {e}')
                    slot_rfid_scrap = 0
                self.box_state.modify_Tn_data(msg[ADDR_POS], str(temperature), 'temperature')
                self.box_state.modify_Tn_data(msg[ADDR_POS], str(dry_and_humidity), 'dry_and_humidity')
                self.box_state.modify_Tn_data(msg[ADDR_POS], str(mode), 'mode')
                self.box_state.modify_Tn_data(msg[ADDR_POS], str(slot_rfid_scrap), 'slot_rfid_scrap')
                logging.info('GET_BOX_STATE slot_rfid_scrap: %s' % slot_rfid_scrap)
        elif cmd == 'GET_BUFFER_STATE':
            buffer_state = msg[DATA_POS]
            self.gcode.respond_info('buffer_state: 0x%x' % buffer_state)
            if buffer_state == 0:
                self.gcode.respond_info('middle')
            elif buffer_state == 1:
                self.gcode.respond_info('full')
            elif buffer_state == 2:
                self.gcode.respond_info('empty')
            self.box_state.modify_Tn_inner_data(msg[ADDR_POS], buffer_state, None, uppart='buffer')
        elif cmd == 'GET_BOX_MODE':
            mode = msg[DATA_POS]
            self.box_state.modify_Tn_data(msg[ADDR_POS], str(mode), 'mode')
        elif cmd == 'GET_HARDWARE_STATUS':
            eeprom_status = msg[DATA_POS]
            dry_and_humidity_status = msg[DATA_POS + 1]
            measuring_wheel_status = msg[DATA_POS + 2]
            buffer_status = msg[DATA_POS + 3]
            left_rfid_card_status = msg[DATA_POS + 4]
            right_rfid_card_status = msg[DATA_POS + 5]
            if eeprom_status & 3 != 0:
                error(key_eeprom_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
            if dry_and_humidity_status & 3 != 0:
                error(key_dry_and_humidity_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state,
                      self.box_save)
            if measuring_wheel_status & 3 != 0:
                error(key_measuring_wheel_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state,
                      self.box_save)
            if buffer_status & 3 != 0:
                error(key_buffer_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            if left_rfid_card_status & 3 != 0:
                error(key_left_rfid_card_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state,
                      self.box_save)
            if right_rfid_card_status & 3 != 0:
                error(key_right_rfid_card_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state,
                      self.box_save)
        elif cmd == 'GET_DRY_MODE':
            num = msg[DATA_POS]
            addr = msg[ADDR_POS]
            box_index = addr - BoxProtol.START_ADDR
            tn_index = f'T{box_index + 1}'
            try:
                dry_mode = msg[DATA_POS + 1]
                temp = msg[DATA_POS + 2]
                humidity = msg[DATA_POS + 3]
                time_high = msg[DATA_POS + 4]
                time_low = msg[DATA_POS + 5]
                time_value = (time_high << 8) | time_low
                material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][num - 1]
                total_time = material_bin.get('total_time')
                if total_time:
                    material_bin['progress'] = int((total_time - time_value) * 100 / total_time)
                    progress = material_bin.get('progress')
                    if progress == 100 and dry_mode == 0:
                        ret = self.communication_get_box_state(addr)
                        error_flags = self.dry_running_info[box_index].error_happened
                        self.communication_set_dry_mode(addr, bytes([0]), bytes([num]), 0, 0, 0)
                        material_bin.update({'progress': 101, 'total_time': 0})
                        if error_flags[num - 1] == 1:
                            material_bin['reason'] = 2
                        elif material_bin.get('reason') != 1:
                            ac = self.box_state.get_Tn_data(box_index + 1, 'ac')
                            if ac == 0:
                                self.gcode.respond_raw(key_dry_heater_ac_not_plugged_err % (box_index + 1,))
                                material_bin['reason'] = 2
                            else:
                                material_bin['reason'] = 0
                                last_dry_mode = material_bin['mode']
                                if last_dry_mode == 1:
                                    self.communication_get_filament_sensor_state(addr, 'MATERIAL')
                                    material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor',
                                                                                        subpart='material')
                                    if num == 1 and material_status & 3 != 0:
                                        material_bin['reason'] = 3
                                    elif num == 2 and material_status & 12 != 0:
                                        material_bin['reason'] = 3
                        error_flags[num - 1] = 0
                        self.dry_running_info[box_index].is_running = False
                    material_bin['target_temp'] = temp
                    material_bin['left_time'] = time_value
                    material_bin['mode'] = dry_mode
                logging.info(f'ldh material_bin update:{material_bin}')
                self.box_state.Tn_data[tn_index]['material_bin_status'][num - 1] = material_bin
            except Exception as e:
                logging.exception(e)
    def timeout_process(self, addr):
        state = self.box_state.get_Tn_data(addr, 'state')
        if state == 'connect':
            if self.box_state.Tn_data['enable'] == 1:
                error(key_timeout % addr, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            self.box_state.modify_Tn_data(addr, data='disconnect', part='state')
    def ret_parse_process(self, data_send, msg):
        msg_pos = {'HEAD': 0, 'ADDR': 1, 'LEN': 2, 'STATE': 3, 'CMD': 4, 'DATA': 5}
        msg_string = ' '.join(hex(x) for x in msg)
        logging.info('msg: %s' % msg_string)
        ret_state = msg[msg_pos['STATE']]
        ret_key = self.parse.get_key_from_value(state, ret_state)
        logging.info('state: %s[0x%x]' % (ret_key, ret_state))
        if ret_state == state['OK']:
            self.process_msg(data_send, msg)
        return ret_key
    def generate_auto_get_rfid_func(self, addr, num):
        def function(eventtime):
            self.communication_get_rfid(addr, num)
            self.communication_get_remain_len(addr, num)
        return function
    def motor_send_data(self, addr, cmd, timeout, state=b'\x00', data=b'', retries_en=True):
        if len(data) == 0:
            data_send = addr + self.parse.parse_num_to_byte(len(cmd) + 2) + state + cmd
        else:
            data_send = addr + self.parse.parse_num_to_byte(len(cmd) + len(data) + 2) + state + cmd + data
        logging.info('data_send: %s' % data_send)
        gcode = self.printer.lookup_object('gcode')
        params = self._serial.cmd_send_data_with_response(data_send, timeout, retries_en=retries_en)
        gcode.respond_info('data_send:%s recv_result:%s' % (str(data_send), str(params)))
        return params or b''
    def is_material_available(self, tnn):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        self.communication_get_filament_sensor_state(Tnn_content['addr'], 'MATERIAL')
        material_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor', subpart='material')
        return bool(material_status & (1 << num_map[Tnn_content['num']]))
    def material_auto_refill(self, eventtime):
        logging.info('material_auto_refill')
        index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
        last_cmd = self.box_save.last_cmd
        if self.box_state.get_Tn_data(0, 0, num=0, uppart='auto_refill') and last_cmd is not None:
            Tnn_content = self.box_state.get_Tnn_content(last_cmd)
            type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
            color = self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
            logging.info('last_cmd: %s, Tnn_content: %s, type: %s, color: %s' % (last_cmd, Tnn_content, type, color))
            same_tnn_list = []
            same_material_list = self.box_state.get_Tn_data(0, 0, num=0, uppart='same_material')
            for i in range(len(same_material_list)):
                if same_material_list[i][index_map['material_type']] == type and \
                       same_material_list[i][index_map['color_value']].lower() == color.lower():
                    same_tnn_list = same_material_list[i][index_map['tnn']]
            logging.info('same_material_list: %s, same_tnn_list: %s' % (same_material_list, same_tnn_list))
            if len(same_tnn_list) < 1:
                logging.warning('no identical supplies')
                self.gcode.respond_info('no identical supplies')
                self.box_state.Tn_data['filament'] = 0
                self.update_filament_pos(self.box_save.last_cmd, None)
                self.box_save.last_cmd_tmp = self.box_save.last_cmd
                self.box_save.last_cmd = None
                error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']),
                      self.gcode, self.reactor, self.print_stats.state, self.box_save)
                return
            tnn_tmp = last_cmd
            next_tnn = None
            for i in range(len(same_tnn_list)):
                tnn_tmp = same_tnn_list[i]
                if tnn_tmp[1] < last_cmd[1] or \
                        (tnn_tmp[1] == last_cmd[1] and tnn_tmp[2] < last_cmd[2]):
                    continue
                if self.is_material_available(tnn_tmp):
                    next_tnn = tnn_tmp
                    break
            if next_tnn is None and len(same_tnn_list) > 0:
                tnn_tmp = same_tnn_list[0]
                if self.is_material_available(tnn_tmp):
                    next_tnn = tnn_tmp
            if next_tnn is None:
                logging.warning('no tray with ingredients found')
                self.gcode.respond_info('no tray with ingredients found')
                self.box_state.Tn_data['filament'] = 0
                self.box_save.last_cmd_tmp = self.box_save.last_cmd
                self.box_save.last_cmd = None
                error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']),
                      self.gcode, self.reactor, self.print_stats.state, self.box_save)
                return
            logging.info('next_tnn = %s' % next_tnn)
            self.gcode.respond_info('next_tnn = %s' % next_tnn)
            self.box_save.last_cmd_tmp = self.box_save.last_cmd
            self.box_save.last_cmd = None
            if next_tnn != self.box_save.last_cmd_tmp:
                tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd_tmp)
                self.box_state.modify_Tn_data(tnn_content['addr'], 'none', 'vender', tnn_content['num'])
                self.box_state.update_same_material_list()
                for vtnn, tnn in self.box_state.get_Tnn_map().items():
                    if tnn == last_cmd:
                        self.gcode.run_script_from_command('BOX_MODIFY_TN %s=%s' % (vtnn, next_tnn))
            for vtnn, tnn in self.box_state.get_Tnn_map().items():
                if tnn == next_tnn:
                    self.box_save.clear_err()
                    self.box_save.material_auto_refill_flag = True
                    self.gcode.run_script_from_command(vtnn)
                    return
        else:
            logging.warning('disable material automatic refill')
            self.gcode.respond_info('disable material automatic refill')
            self.box_state.Tn_data['filament'] = 0
    def check_material_refill(self):
        if self.box_save.error == 'filament_err':
            addr = self.box_save.error_tnn['addr']
            if addr is None:
                logging.warning('[error] addr: %s' % addr)
                return
            self.communication_set_box_mode(addr, 'IDLE')
        if self.box_save.box_filament_err:
            if self.is_use_ending_material:
                self.is_use_ending_material = False
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
                self.reactor.register_callback(self.material_auto_refill)
            else:
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
                logging.warning('no auto refill')
            self.box_save.box_filament_err = False
    def extrusion_all_materials(self):
        temp = self.get_material_target_temp(self.box_save.last_cmd)
        if self.print_stats.state == 'paused' and self.config.has_section('gcode_macro PRINTER_PARAM') \
                and self.printer.lookup_object('gcode_macro PRINTER_PARAM').variables['hotend_temp']:
            temp = self.printer.lookup_object('gcode_macro PRINTER_PARAM').variables['hotend_temp']
            logging.info('hotend_temp: %s' % temp)
        velocity = self.get_material_max_extrusion_speed(self.box_save.last_cmd)
        logging.info('extrude all material, last_cmd: %s, temp: %s' % (self.box_save.last_cmd, temp))
        if velocity is None:
            velocity = self.boxcfg.Tn_extrude_velocity[0]
        else:
            velocity = velocity * 60
        if self.print_stats.state == 'paused' or not self.toolhead.extruder.get_heater().can_extrude:
            self.quickly_wait_heating(temp)
        length = 0
        break_flag = False
        while True:
            self.go_to_extrude_pos()
            ret = self.check_and_extrude(80, velocity, wait=False)
            wait = 80 / velocity * 60
            if wait > 0.5:
                self.reactor.pause(wait - 0.5)
                self.gcode.run_script_from_command('M400')
            else:
                self.gcode.run_script_from_command('M400')
            if ret is False:
                logging.warning('extrude err')
                return False
            self.blow()
            self.nozzle_clean(circle=False)
            length += 80
            if length >= self.boxcfg.max_tube_length:
                logging.warning('extrude more than %d' % self.boxcfg.max_tube_length)
                break
            if break_flag:
                break
            if self.get_filament_sensor_detect() is False:
                break_flag = True
        self.set_cool_temp()
        if self.box_save.last_cmd:
            Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
            self.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
        return True
    def check_printing_used_material(self, addr, num):
        gcode_used_tnn = self.get_gcode_used_tnn()
        for vtnn, tnn in gcode_used_tnn.items():
            tnn_content = self.box_state.get_Tnn_content(tnn)
            if tnn_content['addr'] == addr and tnn_content['num'] == num:
                logging.info('vtnn = %s, tnn = %s, addr = %s, num = %s' % (vtnn, tnn, addr, num))
                return True
            base_addr = tnn_content.get('addr')
            base_num = tnn_content.get('num')
            f_type = self.box_state.get_tn_save_data(base_addr, 'material_type', base_num)
            f_color = self.box_state.get_tn_save_data(base_addr, 'color_value', base_num)
            if f_type != 'unknown' and f_color != 'unknown':
                logging.info(
                    f'check_printing_used_material | vtnn: {vtnn}'
                    f' | Base(type:{f_type}, color:{f_color})')
                current_update_tnn = f'T{addr - BoxProtol.START_ADDR + 1}{num}'
                update_tnn_content = self.box_state.get_Tnn_content(current_update_tnn)
                if update_tnn_content:
                    update_addr = update_tnn_content.get('addr')
                    update_num = update_tnn_content.get('num')
                    update_f_type = self.box_state.get_tn_save_data(update_addr, 'material_type', update_num)
                    update_f_color = self.box_state.get_tn_save_data(update_addr, 'color_value', update_num)
                    logging.info(
                        f'check_printing_used_material | tnn: {current_update_tnn}'
                        f' | Base(type:{f_type}, color:{f_color}) -> '
                        f'Update(type:{update_f_type}, color:{update_f_color})')
                    if f_type == update_f_type and f_color == update_f_color:
                        logging.info(f'check_printing_used_material | Matched! addr: {addr}, num: {num}, '
                                     f'type: {f_type}, color: {f_color}')
                        return True
    def get_gcode_used_tnn(self):
        sdcard = self.printer.lookup_object('virtual_sdcard')
        default_filament_colour = sdcard.gcode_metadata.get('metadata').get('default_filament_colour', None)
        logging.info('default_filament_colour: %s' % default_filament_colour)
        ret = {}
        if default_filament_colour is None:
            logging.warning('do not clear the content')
        else:
            if default_filament_colour:
                for n in range(len(default_filament_colour)):
                    if default_filament_colour[n]:
                        tn = 'T%d' % n
                        vtnn = self.box_state.Tn_map[tn]
                        tnn = self.box_state.Tnn_map[vtnn]
                        ret[vtnn] = tnn
        logging.info('ret: %s' % ret)
        return ret
    def update_state_process(self, addr, data):
        data_map = {'unchanged': 0, 'insert': 1, 'extract': 2, 'completed': 3}
        num_map = {0: 'A', 1: 'B', 2: 'C', 3: 'D'}
        data_string = ' '.join(hex(x) for x in data)
        logging.info('update_state_process, data: %s' % data_string)
        for num in range(4):
            if self.box_save.preloading_en:
                if data[num] == data_map['insert']:
                    if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
                        vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
                        if vender == '-1':
                            self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                        elif vender == 'unknown':
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            if color_value != 'unknown' and color_value != '-1':
                                self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                                material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                                self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                        elif self.check_printing_used_material(addr, num_map[num]):
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            remain_len = self.box_state.get_tn_save_data(addr, 'remain_len', num_map[num])
                            self.box_state.modify_Tn_data(addr, remain_len, 'remain_len', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                            material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                            self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                        else:
                            self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                    else:
                        self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                elif data[num] == data_map['extract']:
                    self.box_state.modify_Tn_data(addr, 'none', 'vender', num_map[num])
                elif data[num] == data_map['completed']:
                    if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
                        vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
                        if vender == '-1':
                            self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                        elif vender == 'unknown':
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            if color_value != 'unknown' and color_value != '-1':
                                self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                                material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                                self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                        else:
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            remain_len = self.box_state.get_tn_save_data(addr, 'remain_len', num_map[num])
                            self.box_state.modify_Tn_data(addr, remain_len, 'remain_len', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                            material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                            self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                    else:
                        func_name = 'auto_get_rfid_addr' + str(addr) + '_num' + str(1 << num)
                        try:
                            func = getattr(self, func_name)
                            self.reactor.register_callback(func)
                        except Exception as err:
                            logging.warning(err)
            else:
                if data[num] == data_map['insert'] or data[num] == data_map['completed']:
                    if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
                        vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
                        if vender == '-1':
                            self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                        elif vender == 'unknown':
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            if color_value != 'unknown' and color_value != '-1':
                                self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                                material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                                self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                        elif self.check_printing_used_material(addr, num_map[num]):
                            self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
                            remain_len = self.box_state.get_tn_save_data(addr, 'remain_len', num_map[num])
                            self.box_state.modify_Tn_data(addr, remain_len, 'remain_len', num_map[num])
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                            material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                            self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                        else:
                            self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                            self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                    else:
                        self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
                        vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
                        if vender == 'unknown':
                            color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
                            if color_value != 'unknown' and color_value != '-1':
                                self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
                                material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
                                self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
                                continue
                        self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
                        self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
                elif data[num] == data_map['extract']:
                    self.box_state.modify_Tn_data(addr, 'none', 'vender', num_map[num])
        self.reactor.register_callback(self.update_tn_save_data)
        self.reactor.register_callback(self.update_same_material_list)
    def send_data(self, addr, cmd, timeout, state=b'\xff', data=b'', report_err=True):
        data_send = None
        num_map = {1: 'A', 2: 'B', 4: 'C', 8: 'D', 0: '0', 15: '0'}
        if len(data) == 0:
            data_send = addr + self.parse.parse_num_to_byte(len(cmd) + 2) + state + cmd
        else:
            data_send = addr + self.parse.parse_num_to_byte(len(cmd) + len(data) + 2) + state + cmd + data
        send_data_string = ' '.join(hex(x) for x in data_send)
        logging.info('data_send: %s' % send_data_string)
        times = 1 if timeout >= TIMEOUT_MAX else 5
        while True:
            params = self._serial.cmd_send_data_with_response(data_send, timeout)
            if cmd == Box_cmd['COMMUNICATION_TEST']:
                ret = params[DATA_POS] if params else None
                return ret
            if params is None:
                if cmd == Box_cmd['GET_BOX_STATE']:
                    return None
                self.timeout_process(int.from_bytes(addr, byteorder='big'))
                return False
            ret_state = self.ret_parse_process(data_send, params)
            if cmd == Box_cmd['EXTRUDE_PROCESS']:
                self.extrude_process_ret_state = ret_state
            if ret_state == 'OK':
                return True
            elif ret_state == 'PARAMS_ERR':
                error(key_params_err % send_data_string, self.gcode, self.reactor, self.print_stats.state,
                      self.box_save)
                return False
            elif ret_state == 'CRC_ERR' or ret_state == 'LENGTH_ERR':
                if times < 0:
                    return False
                times -= 1
                continue
            elif ret_state == 'STATE_ERR':
                if cmd == Box_cmd['EXTRUDE_PROCESS'] and report_err:
                    logging.warning('[warning] cmd: %s, state: %s, report_err: %s' % (cmd, ret_state, report_err))
                    return True
                error(key_state_err % (int.from_bytes(addr, byteorder='big'), int.from_bytes(cmd, byteorder='big')),
                      self.gcode, self.reactor, self.print_stats.state, self.box_save)
                self.box_save.recode_err('state_err', addr=params[ADDR_POS])
                self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'EXTRUDE_ERR1':
                if cmd != Box_cmd['GET_BOX_STATE'] and report_err:
                    error(key_extrude_err1 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode,
                          self.reactor, self.print_stats.state, self.box_save)
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'EXTRUDE_ERR5' and report_err:
                if cmd != Box_cmd['GET_BOX_STATE']:
                    error(key_extrude_err4 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode,
                          self.reactor, self.print_stats.state, self.box_save)
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'EXTRUDE_ERR6':
                return False
            elif ret_state == 'EXTRUDE_ERR7' and report_err:
                if cmd != Box_cmd['GET_BOX_STATE']:
                    error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'EXTRUDE_ERR8':
                return False
            elif ret_state == 'EXTRUDE_ERR9':
                return False
            elif ret_state == 'EXTRUDE_ERR10':
                return False
            elif ret_state == 'RETRUDE_ERR1' and report_err:
                logging.warning('failed to retreat to buffer empty limit')
                return False
            elif ret_state == 'RETRUDE_ERR2' or ret_state == 'RETRUDE_ERR6' \
                    or (ret_state == 'RETRUDE_ERR7' and report_err):
                if cmd != Box_cmd['GET_BOX_STATE'] and report_err:
                    if self.get_filament_sensor_detect():
                        error(key_retrude_err6 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]),
                              self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    else:
                        tmp = data[0] if data[0] in num_map else 0
                        error(key_retrude_err1 % (int.from_bytes(addr, byteorder='big'), num_map[tmp]), self.gcode,
                              self.reactor, self.print_stats.state, self.box_save)
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'RETRUDE_ERR3' and report_err:
                if cmd != Box_cmd['GET_BOX_STATE']:
                    error(key_retrude_err2 % int.from_bytes(addr, byteorder='big'), self.gcode, self.reactor,
                          self.print_stats.state, self.box_save)
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'EXTRUDE_ERR4':
                if cmd != Box_cmd['GET_BOX_STATE']:
                    error(key_filament_err % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode,
                          self.reactor, self.print_stats.state, self.box_save)
                    self.box_state.Tn_data['filament'] = 0
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                return False
            elif ret_state == 'RETRUDE_ERR4' or ret_state == 'RETRUDE_ERR5':
                if self.box_save.last_cmd:
                    last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
                    error(key_filament_err % (int.from_bytes(addr, byteorder='big'), last_Tnn_content['num']),
                          self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    self.box_state.Tn_data['filament'] = 0
                    self.box_save.error_tnn['addr'] = params[ADDR_POS]
                    return False
                logging.warning('last_cmd is None')
                return True
            elif ret_state == 'FILAMENT_ERR':
                if self.Tn_action_flag:
                    logging.warning('Tn_action_flag is %s' % self.Tn_action_flag)
                else:
                    if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
                        self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
                    if self.box_save.last_cmd:
                        if self.box_save.box_filament_err is False:
                            self.box_save.box_filament_err = True
                            self.reactor.register_callback(self.filament_err_tighten_up_event)
                        if self.box_state.get_Tn_data(0, 0, num=0, uppart='auto_refill'):
                            if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
                                if self.is_use_ending_material is False:
                                    self.is_use_ending_material = True
                                    self.box_save.recode_err('filament_err', self.box_save.last_cmd,
                                                             self.box_save.last_cmd, addr=params[ADDR_POS])
                                    logging.info('filament err')
                                return True
                        last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
                        error(key_filament_err % (int.from_bytes(addr, byteorder='big'), last_Tnn_content['num']),
                              self.gcode, self.reactor, self.print_stats.state, self.box_save)
                        self.box_state.Tn_data['filament'] = 0
                        self.box_save.recode_err('filament_err', self.box_save.last_cmd, self.box_save.last_cmd,
                                                 addr=params[ADDR_POS])
                        self.gcode.run_script('BOX_EXTRUSION_ALL_MATERIALS')  # stock: hangs G-code for good inside a command
                        return False
                    else:
                        logging.warning('FILAMENT_ERR, last_cmd is None')
                return True
            elif ret_state == 'UPDATE_STATE':
                msg_pos = {'HEAD': 0, 'ADDR': 1, 'LEN': 2, 'STATE': 3, 'CMD': 4, 'DATA': 5}
                msg_data = params[msg_pos['DATA']:msg_pos['DATA'] + 4]
                msg_addr = params[msg_pos['ADDR']]
                self.update_state_process(msg_addr, msg_data)
                return True
            elif ret_state == 'SPEED_ERR':
                if self.box_save.error != 'filament_err' and self.box_save.last_cmd is not None:
                    error(key_speed_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    self.box_save.recode_err('empty_print', tnn=self.box_save.last_cmd)
                return False
            elif ret_state == 'ENWIND_ERR':
                if self.box_save.error != 'filament_err' and self.box_save.last_cmd is not None:
                    if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
                        self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
                    if self.box_state.resume_flag:
                        logging.warning('wait resume end')
                        return False
                    self.box_save.recode_err('empty_print', tnn=self.box_save.last_cmd)
                    error(key_enwind_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                return False
            elif ret_state == 'MOTOR_LOAD_ERR' and report_err:
                error(key_load_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            return False
    def z_move(self):
        act_z = self.toolhead.get_position()[2]
        if act_z is not None and act_z < 50.0:
            self.box_save.move_z = 50.0 - act_z
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 Z%.2f F600' % self.box_save.move_z)
            self.gcode.run_script_from_command('G90')
    def check_connect(self, addr):
        return self.box_state.get_Tn_data(addr, 'state') == 'connect'
    def check_rfid_valid(self, rfid):
        material_type = rfid[12:17]
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get('id', None)
                        if material_id is not None and material_type == material_id:
                            self.gcode.respond_info('material_type: %s' % material_type)
                            return True
        except Exception as err:
            logging.error('material database get extrusion speed: %s' % err)
        return False
    def rfid_check(self, rfid):
        if rfid == 'unknown' or rfid == 'none':
            return True
        if len(rfid) != 40:
            return False
        return self.check_rfid_valid(rfid)
    def check_same_box(self, tnn):
        if self.box_save.last_cmd is None:
            return True
        if tnn[BOX_NUM_POS] == self.box_save.last_cmd[BOX_NUM_POS]:
            return True
        return False
    def communication_create_connect(self, addr):
        cmd = Box_cmd['CREATE_CONNECT']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['CREATE_CONNECT'])
    def communication_extrude_process(self, addr, num, trigger='', stage=2, report_err=True, extrude=None):
        cmd = Box_cmd['EXTRUDE_PROCESS']
        num_map = {'A': b'\x01', 'B': b'\x02', 'C': b'\x04', 'D': b'\x08'}
        if self.boxcfg.version == 0:
            trigger_pos = {'CONNECTION': b'\x00', 'BUFFER': b'\x01'}
            data = num_map[num] + trigger_pos[trigger]
        elif self.boxcfg.version == 1:
            if extrude:
                data = num_map[num] + self.parse.parse_num_to_byte(stage) + self.parse.parse_num_to_byte(extrude)
            else:
                data = num_map[num] + self.parse.parse_num_to_byte(stage) + b'\x00'
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['EXTRUDE_PROCESS'], data=data,
                              report_err=report_err)
    def communication_retrude_process(self, addr, num, trigger, report_err=True):
        trigger_pos = {'BUFFER': b'\x00', 'MATERIAL': b'\x01'}
        num_map = {'A': b'\x01', 'B': b'\x02', 'C': b'\x04', 'D': b'\x08', '0': b'\x00'}
        cmd = Box_cmd['RETRUDE_PROCESS']
        data = num_map[num] + trigger_pos[trigger]
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['RETRUDE_PROCESS'], data=data,
                              report_err=report_err)
    def communication_ctrl_connection_motor_action(self, addr, act):
        action = {'STOP': b'\x00', 'EXTRUDE': b'\x01', 'RETRUDE': b'\x02'}
        cmd = Box_cmd['CTRL_CONNECTION_MOTOR_ACTION']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['CTRL_CONNECTION_MOTOR_ACTION'],
                              data=action[act])
    def communication_get_filament_sensor_state(self, addr, pos):
        position = {'MATERIAL': b'\x00', 'CONNECTIONS': b'\x01'}
        cmd = Box_cmd['GET_FILAMENT_SENSOR_STATE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_FILAMENT_SENSOR_STATE'],
                              data=position[pos])
    def communication_set_box_mode(self, addr, m, num='0'):
        num_map = {'A': b'\x01', 'B': b'\x02', 'C': b'\x04', 'D': b'\x08', '0': b'\x00'}
        mode = {'PRINT': b'\x00', 'IDLE': b'\x01'}
        cmd = Box_cmd['SET_BOX_MODE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['SET_BOX_MODE'],
                              data=num_map[num] + mode[m])
    def communication_get_buffer_state(self, addr):
        cmd = Box_cmd['GET_BUFFER_STATE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_BUFFER_STATE'])
    def communication_get_rfid(self, addr, num=15):
        num &= 15
        num_encode = self.parse.parse_num_to_byte(num)
        cmd = Box_cmd['GET_RFID']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_RFID'], data=num_encode)
    def communication_get_remain_len(self, addr, num=15):
        num &= 15
        num_encode = self.parse.parse_num_to_byte(num)
        cmd = Box_cmd['GET_REMAIN_LEN']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_REMAIN_LEN'], data=num_encode)
    def communication_get_box_state(self, addr):
        cmd = Box_cmd['GET_BOX_STATE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_BOX_STATE'])
    def communication_get_box_mode(self, addr):
        cmd = Box_cmd['GET_BOX_MODE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_BOX_MODE'])
    def communication_set_pre_loading(self, addr, action, num=15, force=False):
        if (self.print_stats.state == 'printing' or self.print_stats.state == 'paused') and force is False:
            return
        num &= 15
        cmd = Box_cmd['SET_PRE_LOADING']
        num_encode = self.parse.parse_num_to_byte(num)
        action_encode = self.parse.parse_num_to_byte(action)
        times = 0
        for i in range(4):
            if num & (1 << i):
                times += 1
        if action == 0 or action == 1:
            return self.send_data(self.parse.parse_num_to_byte(addr), cmd, TIMEOUT_SHORT_TIME,
                                  data=num_encode + action_encode)
        if self.get_filament_sensor_detect():
            return
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, times * cmd_timeout['SET_PRE_LOADING'],
                              data=num_encode + action_encode)
    def communication_measuring_wheel(self, addr, action):
        cmd = Box_cmd['MEASURING_WHEEL']
        act_map = {'CLEAN': 0, 'GET': 1}
        action_encode = self.parse.parse_num_to_byte(act_map[action])
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['MEASURING_WHEEL'],
                              data=action_encode)
    def communication_tighten_up_enable(self, addr, enable):
        cmd = Box_cmd['TIGHTEN_UP_ENABLE']
        enable_map = {'ENABLE': 0, 'DISABLE': 1}
        enable_encode = self.parse.parse_num_to_byte(enable_map[enable])
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['TIGHTEN_UP_ENABLE'],
                              data=enable_encode)
    def communication_extrude2_process(self, addr, num, trigger):
        trigger_pos = {'CONNECTION': b'\x00', 'BUFFER': b'\x01'}
        num_map = {'A': b'\x01', 'B': b'\x02', 'C': b'\x04', 'D': b'\x08'}
        cmd = Box_cmd['EXTRUDE_PROCESS_MODEL2']
        data = num_map[num] + trigger_pos[trigger]
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['EXTRUDE_PROCESS_MODEL2'], data=data)
    def communication_get_version_sn(self, addr):
        cmd = Box_cmd['GET_VERSION_SN']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_VERSION_SN'])
    def communication_get_hardware_status(self, addr):
        cmd = Box_cmd['GET_HARDWARE_STATUS']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_HARDWARE_STATUS'])
    def communication_set_dry_mode(self, addr, dry_mode, num, temperature, humidity, dry_time):
        cmd = Box_cmd['SET_DRY_MODE']
        data = num + dry_mode + self.parse.parse_num_to_byte(temperature) + self.parse.parse_num_to_byte(humidity) \
            + self.parse.parse_uint16_num_to_byte(dry_time)
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['SET_BOX_MODE'], data=data)
    def communication_get_dry_mode(self, addr, num):
        cmd = Box_cmd['GET_DRY_MODE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_DRY_MODE'], data=num)
    def communication_pause_dry(self, addr, num):
        cmd = Box_cmd['PAUSE_DRY']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['PAUSE_DRY'], data=num)
    def communication_continue_dry(self, addr, num):
        cmd = Box_cmd['CONTINUE_DRY']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['CONTINUE_DRY'], data=num)
    def communication_get_filament_and_buffer_state(self, addr, report_err=True):
        cmd = Box_cmd['GET_FILAMENT_AND_BUFFER_STATE']
        return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['GET_FILAMENT_AND_BUFFER_STATE'],
                              report_err=report_err)
    def communication_auto_dry(self, addr):
        if self.check_minutes > 0:
            self.check_minutes -= 1
            return
        self.check_minutes = self.interval_minutes
        box_idx = addr - 1
        info = self.dry_running_info[box_idx]
        self.communication_get_dry_mode(addr, b'\x01')
        self.communication_get_dry_mode(addr, b'\x02')
        self.communication_get_filament_sensor_state(addr, 'MATERIAL')
        box_data = self.box_state.Tn_data.get(f'T{addr}', {})
        ac_on = box_data.get('ac', 0) == 1
        bins = box_data.get('material_bin_status', [])
        mat_state = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
        has_fault = bool(self.dry_status and (self.dry_status.fault_left or self.dry_status.fault_right))
        other_running = any(x.is_running for i, x in enumerate(self.dry_running_info) if i != box_idx)
        logging.info(f'[DRY-CHECK] Box {box_idx} | AC: {"ON" if ac_on else "OFF"}, '
                     f'Fault: {"YES" if has_fault else "NO"}, Other Running: {"YES" if other_running else "NO"},'
                     f'dry_running_info: {info.running_mode}')
        def get_temp(num_):
            raw_type = self.box_state.get_Tn_data(addr, 'material_type', num_)
            if raw_type == None or raw_type == 'None' or raw_type == -1: return 38
            m_type = self.get_material_type(type=raw_type)
            high_temps = {'ABS', 'ASA', 'PET', 'PETG', 'HIPS', 'ABS-CF', 'ABS-GF', 'PETG-CF', 'PETG-GF', 'PET-CF',
                          'PA', 'PA-CF', 'PPS-CF'}
            return 45 if m_type and m_type.upper() in high_temps else 38
        target_hum, time = info.keep_dry_and_humidity, info.keep_dry_time
        for side, is_auto, idx in (('left', info.dry_auto_left, 0), ('right', info.dry_auto_right, 1)):
            bin_data = bins[idx]
            mode, hum, num = bin_data.get('mode'), bin_data.get('dry_and_humidity'), bin_data.get('num', 0)
            has_mat = bool(mat_state & (3 << idx * 2))
            cmd_byte = bytes([num]) if num in (1, 2) else b'\x00'
            # Compiled by Cython, max() evaluates its second argument first, so stock asks for slot B before A
            # and D before C. Two statements keep that order in plain Python too.
            temp = info.keep_temp
            if not temp:
                if idx == 0:
                    temp = get_temp('B')
                    temp = max(get_temp('A'), temp)
                else:
                    temp = get_temp('D')
                    temp = max(get_temp('C'), temp)
            if mode == 0:
                skip_reason = ('fault_detected' if has_fault else
                               'ac_disconnected' if not ac_on else
                               'bin_empty' if not has_mat else
                               'humidity_normal' if hum < target_hum + 1 else
                               'other_box_running' if other_running else
                               'auto_dry_disabled' if not is_auto else None)
                if skip_reason:
                    logging.info(f'[DRY-IDLE] Box {box_idx} {side} skip start | Reason: {skip_reason} '
                                 f'(hum: {hum}/{target_hum})')
                    continue
                logging.info(f'[DRY-START] Box {box_idx} {side} | Hum: {hum} > Target: {target_hum}, '
                             f'Heater Temp: {temp}, Time: {time}min')
                self.communication_set_dry_mode(addr, b'\x02', cmd_byte, temp, target_hum - 1, time)
                bin_data.update({'total_time': time, 'left_time': time, 'reason': 0})
                self.communication_get_dry_mode(addr, cmd_byte)
                self.dry_running_info[box_idx].running_mode[idx] = 2
                self.dry_running_info[box_idx].is_running = True
            elif mode == 2:
                stop_reason = ('fault_detected' if has_fault else
                               'ac_disconnected' if not ac_on else
                               'bin_empty' if not has_mat else
                               'reached_target' if hum < target_hum - 2 else
                               'other_box_running' if other_running else
                               'auto_dry_disabled' if not is_auto else None)
                if not stop_reason:
                    logging.info(f'[DRY-RUNNING] Box {box_idx} {side} continuing | Hum: {hum} '
                                 f'(Target stop: {target_hum - 3})')
                    continue
                logging.warning(f'[DRY-STOP] Box {box_idx} {side} | Reason: {stop_reason} (hum: {hum})')
                self.communication_set_dry_mode(addr, b'\x00', cmd_byte, temp, target_hum, time)
                self.communication_get_dry_mode(addr, cmd_byte)
                if stop_reason == 'ac_disconnected':
                    self.gcode.respond_raw(key_dry_heater_ac_not_plugged_err % box_idx)
            elif mode == 1:
                logging.info(f'[DRY-MANUAL] Box {box_idx} {side} manual drying | Hum: {hum}, Target: {target_hum}')
            else:
                logging.warning(f'[DRY-UNKNOWN] Box {box_idx} {side} unknown mode {mode} | Hum: {hum}, '
                                f'Target: {target_hum}')
    def communication_test(self, count, timeout, interval, addr, num):
        error_times = 0
        timeout_times = 0
        for i in range(count):
            cmd = Box_cmd['COMMUNICATION_TEST']
            self.gcode.respond_info('%d. addr[%d] test start' % (i, addr))
            ret = self.send_data(self.parse.parse_num_to_byte(addr), cmd, timeout,
                                 data=self.parse.parse_num_to_byte(num))
            if ret is None:
                timeout_times += 1
                self.gcode.respond_info('%d.timeout, TIMEOUT=%.2f, send data: 0x%x' % (timeout_times, timeout, num))
            elif ret != (num + 1) & 0xff:
                error_times += 1
                self.gcode.respond_info('%d.get return data(0x%x) error, send data: 0x%x' % (error_times, ret, num))
            self.reactor.pause(self.reactor.monotonic() + interval)
            self.gcode.respond_info('%d. addr[%d] test finish' % (i, addr))
    def z_restore(self):
        max_accel = self.toolhead.get_max_accel()
        self.gcode.run_script_from_command('M204 S1000')
        if self.box_save.move_z:
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0')
            self.gcode.run_script_from_command('G0 Z-%.2f F600' % self.box_save.move_z)
            self.gcode.run_script_from_command('G90')
            self.box_save.move_z = 0.0
        self.gcode.run_script_from_command('M204 S%s' % max_accel)
    def z_down(self):
        max_accel = self.toolhead.get_max_accel()
        self.gcode.run_script_from_command('M204 S1000')
        act_z = self.toolhead.get_position()[2]
        z_max = self.config.getsection('stepper_z').getfloat('position_max')
        if 'z' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            return
        if self.toolhead.extruder.get_heater().can_extrude:
            ret = self.check_and_extrude(-1, 180, wait=False)
            if ret is False:
                logging.warning('extrude err')
                self.box_state.clear_e_err()
            ret = self.check_and_extrude(-2, 360, wait=False)
            if ret is False:
                logging.warning('extrude err')
                self.box_state.clear_e_err()
        if z_max - act_z > 0.5:
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command(
                'SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0.5')
            self.gcode.run_script_from_command('G0 Z0.5 F600')
            self.gcode.run_script_from_command('G90')
            self.box_save.move_z = 0.5
        self.gcode.run_script_from_command('M204 S%s' % max_accel)
        self.gcode.run_script_from_command('M400')
    def move_to_cut(self):
        extrude_velocity = self.get_material_max_extrusion_speed(type=self.remain_material.type)
        if extrude_velocity is None:
            extrude_velocity = self.boxcfg.Tn_extrude_velocity[0]
        else:
            extrude_velocity = extrude_velocity * 60
        if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            self.gcode.run_script_from_command('G28 X Y')
            self.gcode.run_script_from_command('BED_MESH_CLEAR')
        if self.get_filament_sensor_detect() is False:
            return True
        if self.boxcfg.has_extrude_pos != 1:
            self.z_move()
            self.gcode.run_script_from_command('G90')
            self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
                self.boxcfg.pre_cut_pos_x, self.boxcfg.cut_velocity))
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
        if self.toolhead.extruder.get_heater().can_extrude:
            ret = self.check_and_extrude(-2, 360, wait=False)
            if ret is False:
                logging.warning('extrude err')
                self.box_state.clear_e_err()
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
            self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
        self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
            self.boxcfg.pre_cut_pos_x, self.boxcfg.cut_velocity))
        if self.cut.switch_pin:
            if self.cut.state() is False:
                error(key_cutter_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                return False
        self.gcode.run_script_from_command('M400')
        max_accel = self.toolhead.get_max_accel()
        max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000')
        self.set_flushing_sign()
        if self.cut.switch_pin:
            for cut_cycle_index in range(3):
                self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                    self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity * 0.3))
                self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=3000 ACCEL_TO_DECEL=3000')
                self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                    self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
                self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                    self.boxcfg.cut_pos_x + self.boxcfg.cut_push_rod, self.boxcfg.pre_cut_pos_y,
                    self.boxcfg.cut_velocity * 0.3))
                self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000')
                self.gcode.run_script_from_command('M400')
                if cut_cycle_index == 0 and self.toolhead.extruder.get_heater().can_extrude:
                    ret = self.check_and_extrude(-2, 360)
                    if ret is False:
                        logging.warning('extrude err')
                        return False
                if self.cut.cut_present:
                    self.gcode.respond_info('[box] cut to return OK')
                    break
                cycle_time = 0
                for _ in range(3):
                    self.reactor.pause(self.reactor.monotonic() + 1)
                    if self.cut.cut_present:
                        break
                    cycle_time += 1
                if cycle_time < 3:
                    self.gcode.respond_info('[box] cut to return_3 OK')
                    break
                if self.cut.cut_present:
                    break
                self.cut.cut_return_failed += 1
                self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
                cut_cycle_index += 1
            self.reset_flushing_sign()
            if cut_cycle_index >= 3:
                self.gcode.respond_info('[box] cut to return failed')
                cut_cycle_index = 0
            if self.cut.state() is False:
                error(key_cut_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                return False
            if self.toolhead.extruder.get_heater().can_extrude:
                ret = self.check_and_extrude(7, extrude_velocity, wait=False)
                if ret is False:
                    logging.warning('extrude err')
                    return False
                ret = self.check_and_extrude(-7, 300, wait=False)
                if ret is False:
                    logging.warning('extrude err')
                    return False
        else:
            for i in range(3):
                self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                    self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
                self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                    self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
            self.gcode.run_script_from_command('M400')
            if self.toolhead.extruder.get_heater().can_extrude:
                self.gcode.run_script_from_command('G91')
                self.gcode.run_script_from_command('G0 E-2 F600')
                self.gcode.run_script_from_command('G90')
            self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel,
                                                                                                  max_accel_to_decel))
        return True
    def cut_hall_find_test(self):
        max_accel = self.toolhead.get_max_accel()
        max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=500 ACCEL_TO_DECEL=300')
        if self.cut.switch_pin:
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
            self.gcode.run_script_from_command('M400')
            if self.cut.cut_present:
                self.cut.cut_return_failed += 1
                self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
            else:
                self.cut.cut_succeed_num += 1
                self.gcode.respond_info('self.cut_succeed_num: %d' % self.cut.cut_succeed_num)
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
            self.gcode.run_script_from_command('M400')
            if self.cut.cut_present:
                self.cut.cut_succeed_num += 1
                self.gcode.respond_info('self.release_succeed_num: %d' % self.cut.cut_release_succeed)
            else:
                self.cut.cut_return_failed += 1
                self.gcode.respond_info('cself.release_failed_num: %d' % self.cut.cut_release_failed)
            self.gcode.run_script_from_command('G0 X100 Y%.2f F%.2f' % (
                self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
            self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel,
                                                                                                  max_accel_to_decel))
    def cut_hall_find_zero(self):
        if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            self.gcode.run_script_from_command('G28 X Y')
        self.gcode.run_script_from_command('G1 Y20 F6000')
        self.gcode.run_script_from_command('G1 X-3 F6000')
        self.cut.cut_hall_move = 0
        for i in range(50):
            if self.cut.state() is False:
                self.cut.cut_hall_move += -4
                self.gcode.respond_info('self.cut.cut_hall_move111: %f' % self.cut.cut_hall_move)
                break
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G1 x-0.1 F600')
            self.gcode.run_script_from_command('G90')
            self.gcode.run_script_from_command('M400')
            self.cut.cut_hall_move += -0.1
        logging.info('self.boxcfg.cut_pos_x: %f' % self.boxcfg.cut_pos_x)
    def go_to_extrude_pos(self):
        if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            self.gcode.run_script_from_command('G28 X Y')
            self.gcode.run_script_from_command('BED_MESH_CLEAR')
        self.set_flushing_sign()
        y_pos = self.toolhead.get_position()[1]
        self.gcode.run_script_from_command('G90')
        if y_pos <= self.boxcfg.safe_pos_y:
            self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
                self.boxcfg.safe_pos_y, 24000))
            self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
                self.boxcfg.clean_left_pos_x + 4, 24000))
        else:
            self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
                self.boxcfg.clean_left_pos_x, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
            self.boxcfg.clean_left_pos_y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
            self.boxcfg.clean_left_pos_x, self.boxcfg.extrude_pos_y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
            self.boxcfg.extrude_pos_x, self.boxcfg.extrude_pos_y, self.boxcfg.clean_velocity))
    def blow(self):
        fan0_value = self.box_save.output_pin_fan0.last_value * self.box_save.output_pin_fan0.scale
        self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=255')
        self.gcode.run_script_from_command('G4 P5000')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % fan0_value)
    def convert_scv(self, cv):
        try:
            self.scv.r = cv[0]
            self.scv.g = cv[1]
            self.scv.b = cv[2]
        except Exception as err:
            logging.warning('convert_scv err, cv: %s' % cv)
            return False
        return True
    def convert_tcv(self, cv):
        try:
            self.tcv.r = cv[0]
            self.tcv.g = cv[1]
            self.tcv.b = cv[2]
        except Exception as err:
            logging.warning('convert_tcv err, cv: %s' % cv)
            return False
        return True
    def quickly_wait_heating(self, set_temp):
        self.gcode.run_script_from_command('M104 S%.2f' % set_temp)
        target_temp = self.toolhead.extruder.get_heater().target_temp
        while True:
            if self.is_shutdown:
                return
            cur_temp = self.toolhead.extruder.get_heater().smoothed_temp
            if target_temp - 10 <= cur_temp <= target_temp + 10 and self.toolhead.extruder.get_heater().can_extrude:
                break
            self.reactor.pause(self.reactor.monotonic() + 0.5)
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E0.01 F60')
        self.gcode.run_script_from_command('G90')
    def get_material_target_temp(self, tnn=None, type=None):
        if tnn is None and type is None:
            logging.warning('last_tnn is none')
            return self.boxcfg.Tn_extrude_temp
        _type = type
        if _type is None:
            Tnn_content = self.box_state.get_Tnn_content(tnn)
            _type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
            if _type is None or _type == 'None':
                logging.warning('failed to obtain consumable type')
                return self.boxcfg.Tn_extrude_temp
        _type = _type[1:6]
        next_temp = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get('id', None)
                        nozzle_temp = material_list[i].get('kvParam', {}).get('nozzle_temperature', None)
                        if material_id is not None and nozzle_temp is not None and material_id == _type:
                            next_temp = int(nozzle_temp)
                            break
        except Exception as err:
            logging.error('material database get nozzle temp: %s' % err)
        if next_temp is None:
            logging.warning('get material target temp fail')
            return self.boxcfg.Tn_extrude_temp
        logging.info('get next material temp: %d' % next_temp)
        return next_temp
    def get_material_target_max_temp(self, tnn=None, type=None):
        if tnn is None and type is None:
            logging.warning('last_tnn is none')
            return self.boxcfg.Tn_extrude_temp
        _type = type
        if _type is None:
            Tnn_content = self.box_state.get_Tnn_content(tnn)
            _type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
            if _type is None or _type == 'None':
                logging.warning('failed to obtain consumable type')
                return self.boxcfg.Tn_extrude_temp
        _type = _type[1:6]
        next_temp = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get('id', None)
                        nozzle_max_temp = material_list[i].get('base', {}).get('maxTemp', None)
                        if material_id is not None and nozzle_max_temp is not None and material_id == _type:
                            next_temp = int(nozzle_max_temp)
                            break
        except Exception as err:
            logging.error('material database get nozzle max temp: %s' % err)
        if next_temp is None:
            logging.warning('get material target max temp fail')
            return self.boxcfg.Tn_extrude_temp
        logging.info('get next material max temp: %d' % next_temp)
        return next_temp
    def get_material_type(self, tnn=None, type=None):
        if tnn is None and type is None:
            logging.warning('last_tnn is none')
            return None
        _type = type
        if _type is None:
            Tnn_content = self.box_state.get_Tnn_content(tnn)
            _type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
            if _type is None or _type == 'None':
                logging.warning('failed to obtain consumable type')
                return None
        _type = _type[1:6]
        meterial_type = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get('id', None)
                        meterialType = material_list[i].get('base', {}).get('meterialType', None)
                        if material_id is not None and meterialType is not None and material_id == _type:
                            meterial_type = meterialType
                            break
        except Exception as err:
            logging.error('material database get nozzle temp: %s' % err)
        if meterial_type is None:
            logging.warning('get material base type fail')
            return None
        logging.info('get next material type: %s' % meterial_type)
        return meterial_type
    def get_flush_temp(self, last_tnn, current_tnn):
        last_temp = self.get_material_target_temp(type=self.remain_material.type)
        next_temp = self.get_material_target_temp(current_tnn)
        flush_temp = max(last_temp, next_temp)
        self.gcode.respond_info('flush_temp: %d' % flush_temp)
        return last_temp, next_temp, flush_temp
    def get_flush_max_temp(self, last_tnn, current_tnn):
        last_max_temp = self.get_material_target_max_temp(type=self.remain_material.type)
        next_max_temp = self.get_material_target_max_temp(current_tnn)
        flush_max_temp = max(last_max_temp, next_max_temp)
        self.gcode.respond_info('flush_max_temp: %d' % flush_max_temp)
        return last_max_temp, next_max_temp, flush_max_temp
    def get_material_max_extrusion_speed(self, tnn=None, type=None):
        if tnn is None and type is None:
            logging.warning('last_tnn is none')
            return None
        _type = type
        if _type is None:
            Tnn_content = self.box_state.get_Tnn_content(tnn)
            _type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
            if _type is None or _type == 'None':
                logging.warning('failed to obtain consumable type')
                return None
        _type = _type[1:6]
        max_extrusion_speed = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get('id', None)
                        max_volumetric_speed = material_list[i].get('kvParam', {}).get(
                            'filament_max_volumetric_speed', None)
                        if material_id is not None and max_volumetric_speed is not None \
                                and material_id == _type:
                            self.gcode.respond_info('max_volumetric_speed: %s' % max_volumetric_speed)
                            max_extrusion_speed = float(max_volumetric_speed) / 2.4
                            break
        except Exception as err:
            logging.error('material database get extrusion speed: %s' % err)
        if max_extrusion_speed is None:
            logging.warning('get material extrusion speed fail')
            return None
        logging.info('get material extrusion speed: %d' % max_extrusion_speed)
        return max_extrusion_speed
    def get_flush_velocity(self, last_tnn, current_tnn):
        baseline_nozzle = getattr(self.boxcfg, 'baseline_nozzle_diameter', 0.4) or 0.4
        nozzle_diameter = self._get_nozzle_diameter(baseline_nozzle)
        next_speed = self.get_material_max_extrusion_speed(current_tnn)
        if next_speed:
            logging.info('next material max extrusion speed: %.2f mm/s' % next_speed)
        else:
            try:
                logging.info('try to get extrusion speed from config')
                next_speed = self.boxcfg.Tn_extrude_velocity[0] / 60
            except Exception:
                logging.info('set extrusion speed to 360 as default')
                next_speed = 6
        base_speed = min(next_speed * 60, 360)
        scale = 1.0
        if baseline_nozzle <= 0:
            logging.warning('baseline_nozzle invalid, fallback scale=1')
        else:
            scale = nozzle_diameter / baseline_nozzle
        adjusted_speed = base_speed * scale
        velocity = [adjusted_speed]
        percent = [1]
        logging.info('flush_velocity: next=%.2f base=%.2f nozzle=%.2f(base=%.2f) scale=%.3f '
                     'feed=%.1f(mm/min)' % (next_speed, base_speed, nozzle_diameter,
                                            baseline_nozzle, scale, velocity[0]))
        return velocity, percent
    def _get_nozzle_diameter(self, baseline_nozzle=0.4):
        nd = None
        try:
            extruder = self.printer.lookup_object('extruder')
            if extruder:
                nd = getattr(extruder, f'_{extruder.__class__.__name__}__nozzle_diameter', None)
                logging.info('get nozzle diameter: user_nozzle_diameter %.2f' % nd)
        except Exception:
            logging.info('get nozzle diameter: user_nozzle_diameter not found, fallback to default')
        if nd is None or nd <= 0:
            logging.info('get nozzle diameter: invalid value, fallback to default')
            return baseline_nozzle
        return nd
    def material_volume_to_length(self, volume):
        return volume / 2.4
    def get_flush_len(self, scv, tcv):
        if self.convert_scv(scv) is False or self.convert_tcv(tcv) is False:
            return None
        flush_volume = self.ffi_lib.get_flushing_volume(self.scv[0], self.tcv[0])
        self.gcode.respond_info('flush_volume: %d, nozzle_volume: %d'
                                % (flush_volume, self.boxcfg.nozzle_volume))
        flush_len = self.material_volume_to_length(flush_volume + self.boxcfg.nozzle_volume) \
            * self.boxcfg.flush_multiplier
        self.gcode.respond_info('flush_len: %f' % flush_len)
        return flush_len
    def cal_flush_list(self, src_length, cal_length):
        remain_length = src_length
        if src_length <= self.boxcfg.box_need_clean_length_max:
            if src_length >= self.boxcfg.box_first_clean_length:
                cal_length.append(src_length)
            else:
                cal_length.append(self.boxcfg.box_first_clean_length)
        else:
            cal_length.append(self.boxcfg.box_first_clean_length)
            remain_length -= self.boxcfg.box_first_clean_length
            count = 1
            while remain_length >= self.boxcfg.box_need_clean_length:
                cal_length.append(self.boxcfg.box_need_clean_length)
                remain_length -= self.boxcfg.box_need_clean_length
                count += 1
            if count == 1 and remain_length > 0:
                cal_length.append(self.boxcfg.box_need_clean_length)
            elif count >= 2 and remain_length > 0:
                remain_everage = (remain_length - (self.boxcfg.box_need_clean_length_max
                                                   - self.boxcfg.box_first_clean_length)) / (count - 1)
                if remain_length <= self.boxcfg.box_need_clean_length_max - self.boxcfg.box_need_clean_length:
                    cal_length[count - 1] += remain_length
                elif remain_everage > self.boxcfg.box_need_clean_length_max - self.boxcfg.box_need_clean_length:
                    cal_length.append(self.boxcfg.box_need_clean_length)
                else:
                    cal_length[0] = self.boxcfg.box_need_clean_length_max
                    for i in range(count - 1):
                        cal_length[i + 1] += remain_everage
    def Tn_Extrude(self, extrude, velocity, temp, max_temp=None, percent=None, tnn=None):
        self.quickly_wait_heating(temp)
        self.gcode.run_script_from_command('G91')
        Tnn_content = self.box_state.get_Tnn_content(tnn) if tnn != None else None
        logging.info('extrude = %s, velocity: %s, temp: %s, percent: %s, tnn: %s' % (extrude, velocity, temp, percent,
                                                                                     tnn))
        if percent is None or len(percent) == 1:
            coefficient = 1 if percent is None else percent[0]
            if tnn is None or extrude < 0:
                ret = self.check_and_extrude(extrude * coefficient, velocity[0])
                if ret is False:
                    logging.warning('extrude err')
                    return False
            else:
                diff = 0
                ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
                if ret is False:
                    return False
                last_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
                remain_length = extrude * coefficient
                length = []
                self.cal_flush_list(extrude * coefficient, length)
                logging.info('length: %s' % length)
                for i in range(len(length)):
                    if i > 0 and i == len(length) - 1:
                        ret = self.check_flush_temp_and_extrude(length[i], self.boxcfg.max_temp_flush_times, temp,
                                                                max_temp, velocity, max_temp_flush=True)
                    else:
                        ret = self.check_flush_temp_and_extrude(length[i], i, temp, max_temp, velocity,
                                                                max_temp_flush=True)
                    if ret is False:
                        return False
                    ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
                    if ret is False:
                        return False
                    current_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
                    diff += current_measuring_wheel - last_measuring_wheel
                    logging.info('last_measuring_wheel = %s, current_measuring_wheel = %s, diff = %s'
                                 % (last_measuring_wheel, current_measuring_wheel, diff))
                    last_measuring_wheel = current_measuring_wheel
                    self.blow()
                    if self.box_save.error is not None:
                        logging.warning('error: %s' % self.box_save.error)
                        return False
                    if i != len(length) - 1:
                        self.nozzle_clean(circle=False)
                    else:
                        self.nozzle_clean()
                if abs(diff) < abs(self.boxcfg.diff_length):
                    error(key_nozzle_blocked_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    return False
        else:
            if Tnn_content != None:
                ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
                if ret is False:
                    return False
                last_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
                remain_length = 0
                for i in range(len(percent)):
                    ret = self.check_and_extrude(extrude * percent[i], velocity[i])
                    if ret is False:
                        logging.warning('extrude err')
                        return False
                    remain_length += extrude * percent[i]
                    if remain_length >= 2 * self.boxcfg.buffer_empty_len:
                        ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
                        if ret is False:
                            return False
                        current_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
                        diff = current_measuring_wheel - last_measuring_wheel
                        logging.info('last_measuring_wheel = %s, current_measuring_wheel = %s, diff = %s'
                                     % (last_measuring_wheel, current_measuring_wheel, diff))
                        last_measuring_wheel = current_measuring_wheel
                        remain_length = 0
                        if abs(diff) < abs(self.boxcfg.diff_length):
                            error(key_nozzle_blocked_err, self.gcode, self.reactor, self.print_stats.state,
                                  self.box_save)
                            return False
                    self.blow()
                    self.nozzle_clean()
                    self.go_to_extrude_pos()
            else:
                for i in range(len(percent)):
                    ret = self.check_and_extrude(extrude * percent[i], velocity[i])
                    if ret is False:
                        logging.warning('extrude err')
                        return False
                    self.blow()
                    self.nozzle_clean()
                    self.go_to_extrude_pos()
        return True
    def nozzle_clean(self, circle=True):
        clean_offset_pos = self.reactor.monotonic() % 3
        self.gcode.respond_info('temp_pos:%s' % str(clean_offset_pos))
        if circle:
            self.set_flushing_sign()
        self.gcode.run_script_from_command('G90')
        max_accel = self.toolhead.get_max_accel()
        max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=5000')
        y_pos = self.toolhead.get_position()[1]
        if y_pos < self.boxcfg.safe_pos_y:
            self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_right_pos_x,
                                                                   self.boxcfg.clean_velocity))
            self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_pos_right, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_left_pos_x,
                                                               self.boxcfg.clean_velocity))
        if circle:
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F12000' % (
                self.boxcfg.clean_pos_left + clean_offset_pos, self.boxcfg.clean_pos_middle_y))
            self.gcode.run_script_from_command('G2 I4 J0 P1 F10000')
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F10000' % (
                self.boxcfg.clean_pos_right - clean_offset_pos, self.boxcfg.clean_pos_middle_y))
            self.gcode.run_script_from_command('G3 I-4 J0 P1 F10000')
        for i in range(3):
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                self.boxcfg.clean_right_pos_x, self.boxcfg.clean_right_pos_y, self.boxcfg.clean_velocity))
            self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
                self.boxcfg.extrude_pos_x, self.boxcfg.clean_left_pos_y, self.boxcfg.clean_velocity))
        if circle:
            self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
                self.boxcfg.clean_right_pos_x, self.boxcfg.clean_velocity))
            self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
                self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel,
                                                                                                  max_accel_to_decel))
        if circle:
            self.reset_flushing_sign()
    def move_to_safe_pos(self):
        if 'xy' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            return
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('G0 Y%.2f F%.2f'
                                           % (self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f F%.2f'
                                           % (self.boxcfg.safe_pos_x, self.boxcfg.clean_velocity))
        self.reset_flushing_sign()
    def get_filament_sensor_detect(self):
        if self.filament_switch_sensor is None:
            return True
        if self.filament_switch_sensor.runout_helper.filament_present == 1:
            logging.info('filament_sensor true')
            return True
        else:
            logging.info('filament_sensor false')
            return False
    def get_five_way_sensor_detect(self):
        five_way_filament = False
        for addr in range(1, 5):
            if self.check_connect(addr):
                self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
                connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
                if connections_status != 0:
                    five_way_filament = True
                    break
        return five_way_filament
    def set_temp(self):
        temp = self.get_material_target_temp(tnn=self.box_save.last_cmd, type=self.remain_material.type)
        self.quickly_wait_heating(temp)
        self.gcode.run_script_from_command('M400')
    def cut_material(self):
        self.box_save.save_fan()
        temp = self.get_material_target_temp(tnn=self.box_save.last_cmd, type=self.remain_material.type)
        self.gcode.run_script_from_command('M104 S%.2f' % temp)
        if self.toolhead.extruder.get_heater().can_extrude is False:
            self.go_to_extrude_pos()
        self.quickly_wait_heating(temp)
        self.gcode.run_script_from_command('M400')
        return self.move_to_cut()
    def cut_hall_zero(self):
        self.cut_hall_find_zero()
    def cut_hall_test(self):
        self.cut_hall_find_test()
    def update_filament_pos(self, tnn, data):
        addr = int(tnn[1])
        num = tnn[2]
        tmp = num if data else 'None'
        self.box_state.modify_Tn_data(addr, tmp, 'filament', num)
    def extrude_process_auto_retry_process(self, tnn, type, retry):
        tnn_content = self.box_state.get_Tnn_content(tnn)
        retry_index = {'auto_retry_connection': 0, 'auto_retry_filament_sensor': 1,
                       'auto_retry_filament_sensor_second': 2, 'auto_retry_extruder_gear': 3}
        if type == 'auto_retry_connection':
            ret = self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
            if ret is False:
                return ret
            ret = self.communication_retrude_process(tnn_content['addr'], tnn_content['num'], 'MATERIAL')
            if ret is False:
                logging.warning('auto_retry_connection retrude_process failed')
                return ret
            ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
            if ret is False:
                logging.warning('auto_retry_connection extrude_process stage=0 failed')
                return ret
            return True
        elif type == 'auto_retry_filament_sensor':
            self.make_material_loose()
            retry[retry_index['auto_retry_filament_sensor']] += 1
            ret = self.box_extrude_material_part(tnn, retry)
            return ret
        elif type == 'auto_retry_filament_sensor_second':
            retry[retry_index['auto_retry_filament_sensor_second']] += 1
            retry[retry_index['auto_retry_filament_sensor']] = 0
            ret = self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
            if ret is False:
                return ret
            ret = self.communication_retrude_process(tnn_content['addr'], tnn_content['num'], 'MATERIAL')
            if ret is False:
                logging.warning('auto_retry_filament_sensor_second retrude_process failed')
                return ret
            ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
            if ret is False:
                logging.warning('auto_retry_connection extrude_process stage=0 failed')
                return ret
            ret = self.box_extrude_material_part(tnn, retry)
            return ret
        elif type == 'auto_retry_extruder_gear':
            retry[retry_index['auto_retry_extruder_gear']] += 1
            retry[retry_index['auto_retry_filament_sensor']] = 0
            retry[retry_index['auto_retry_filament_sensor_second']] = 0
            self.move_to_cut()
            self.go_to_extrude_pos()
            self.box_retrude_material()
            ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
            if ret is False:
                logging.warning('auto_retry_connection extrude_process stage=0 failed')
                return ret
            ret = self.box_extrude_material_part(tnn, retry)
            return ret
    def make_material_loose(self):
        logging.info('move to retry')
        x = self.config.getsection('stepper_x').getfloat('position_max') - 10
        y = self.boxcfg.safe_pos_y - 10
        self.gcode.run_script_from_command('BOX_NOZZLE_CLEAN')
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y / 2, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y, self.boxcfg.clean_velocity))
        self.gcode.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.gcode.run_script_from_command('M400')
    def box_retrude_material_filament_err_part(self):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
        self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
        material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor',
                                                           subpart='material')
        if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
            logging.info('is filament error')
            self.communication_set_box_mode(last_Tnn_content['addr'], 'PRINT', last_Tnn_content['num'])
            self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
            ret = self.extrusion_all_materials()
            self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
            self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
            material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor',
                                                               subpart='material')
            if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
                self.box_state.modify_Tn_data(last_Tnn_content['addr'], 'none', 'vender', last_Tnn_content['num'])
                self.box_state.update_same_material_list()
            self.update_Tnn_map()
            self.retrude_process_clear_flag()
            return False
        return True
    def use_ending_material_flag_clear(self):
        if self.is_use_ending_material:
            self.is_use_ending_material = False
            logging.info('use_ending_material_flag_clear')
            if self.box_save.error == 'filament_err':
                self.box_save.clear_err()
    def retrude_process_clear_flag(self):
        self.use_ending_material_flag_clear()
        if self.box_save.last_cmd:
            self.box_save.last_cmd_tmp = self.box_save.last_cmd
            self.update_filament_pos(self.box_save.last_cmd, None)
            self.box_save.last_cmd = None
    def box_retrude_material(self):
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if self.box_save.last_cmd is None:
            if self.get_filament_sensor_detect():
                sensor_status = [[], []]
                self.quickly_wait_heating(self.boxcfg.Tn_extrude_temp)
                for addr in range(1, 5):
                    if not self.check_connect(addr): continue
                    self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
                    self.communication_get_filament_sensor_state(addr, 'MATERIAL')
                    connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor',
                                                                          subpart='connections')
                    material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
                    logging.info(f'addr: {addr}, connections_status: {connections_status}, '
                                 f'material_status: {material_status}')
                    if connections_status == 0:
                        continue
                    ret = self.communication_set_box_mode(addr, 'IDLE')
                    if ret is False:
                        return False
                    retrude_num = chr(connections_status.bit_length() - 1 + 65)
                    ret = self.communication_retrude_process(addr, retrude_num, 'BUFFER')
                    logging.info(f'retrude buffer, addr: {addr}, num: {retrude_num}, ret: {ret}')
                    if ret is False:
                        if self.box_save.error == 'state_err':
                            logging.warning('state_err')
                            return False
                        if self.get_filament_sensor_detect():
                            error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                            return False
                        self.communication_set_box_mode(addr, 'IDLE')
                        for num in num_map:
                            if (material_status & (1 << num_map[num])) != 0 \
                                    and (connections_status & (1 << num_map[num])) != 0:
                                ret = self.communication_retrude_process(addr, num, 'MATERIAL')
                                if ret is False:
                                    logging.warning(
                                        '[retrude error] buffer empty error and failed to retrude to material sensor')
                                    self.box_save.error_tnn['addr'] = addr
                                    return False
                            elif (material_status & (1 << num_map[num])) == 0 \
                                    and (connections_status & (1 << num_map[num])) != 0:
                                error(key_material_err % (addr, num), self.gcode, self.reactor,
                                      self.print_stats.state, self.box_save)
                                return ret
                        continue
                    if self.toolhead.extruder.get_heater().can_extrude is not True:
                        self.quickly_wait_heating(self.boxcfg.Tn_extrude_temp)
                    sensor_status[0] = []
                    sensor_status[1] = []
                    for num in num_map:
                        if connections_status & (1 << num_map[num]):
                            if material_status & (1 << num_map[num]):
                                sensor_status[0].append(num)
                            else:
                                sensor_status[1].append(num)
                    for num in sensor_status[0]:
                        ret = True
                        for times in range(3):
                            ret = self.Tn_Extrude(self.boxcfg.Tn_retrude, self.boxcfg.Tn_retrude_velocity,
                                                  self.boxcfg.Tn_extrude_temp)
                            if ret is False:
                                self.box_state.clear_e_err()
                                return False
                            ret = self.communication_retrude_process(addr, num, 'BUFFER')
                            if ret is False:
                                break
                        if ret is False:
                            if self.box_save.error == 'state_err':
                                logging.warning('state_err')
                                return False
                            if self.get_filament_sensor_detect():
                                error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                                return False
                            ret = self.communication_set_box_mode(addr, 'IDLE')
                            if ret is False:
                                return False
                        self.gcode.run_script_from_command('G91')
                        self.gcode.run_script_from_command('G0 E-10 F60')
                        self.gcode.run_script_from_command('G90')
                        ret = self.communication_retrude_process(addr, num, 'MATERIAL')
                        if ret is False:
                            return False
                        self.retrude_process_clear_flag()
                        if self.get_filament_sensor_detect():
                            error(key_retrude_err4, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                            return False
                        return True
                self.retrude_process_clear_flag()
                if self.get_filament_sensor_detect():
                    error(key_sensor_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                    return False
            else:
                for addr in range(1, 5):
                    if not self.check_connect(addr): continue
                    self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
                    self.communication_get_filament_sensor_state(addr, 'MATERIAL')
                    connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor',
                                                                          subpart='connections')
                    material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
                    for num in num_map:
                        if (connections_status & material_status & (1 << num_map[num])) != 0:
                            ret = self.communication_set_box_mode(addr, 'IDLE')
                            if ret is False:
                                return False
                            ret = self.communication_retrude_process(addr, num, 'MATERIAL')
                            if ret is False:
                                self.box_save.error_tnn['addr'] = addr
                                return False
                self.retrude_process_clear_flag()
                return True
        else:
            last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
            ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
            if ret is False:
                return False
            ret = self.box_retrude_material_filament_err_part()
            if ret == False:
                return True
            velocity, _ = self.get_flush_velocity(self.box_save.last_cmd, self.box_save.last_cmd)
            _, _, flush_temp = self.get_flush_temp(self.box_save.last_cmd, self.box_save.last_cmd)
            if self.get_filament_sensor_detect():
                ret = True
                for i in range(3):
                    ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'],
                                                             'BUFFER')
                    if ret is False:
                        break
                    ret = self.Tn_Extrude(self.boxcfg.Tn_retrude, velocity, flush_temp)
                    if ret is False:
                        self.box_state.clear_e_err()
                        return False
                if ret is False:
                    if self.box_save.error == 'state_err':
                        logging.warning('state_err')
                        return False
                    if self.get_filament_sensor_detect():
                        error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                        return False
                    ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
                    if ret is False:
                        return False
                else:
                    ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'],
                                                             'BUFFER')
                    if ret is False:
                        if self.box_save.error == 'state_err':
                            logging.warning('state_err')
                            return False
                        if self.get_filament_sensor_detect():
                            error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                            return False
                        ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
                        if ret is False:
                            return False
                self.gcode.run_script_from_command('G91')
                self.gcode.run_script_from_command('G0 E-10 F60')
                self.gcode.run_script_from_command('G90')
            ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'MATERIAL',
                                                     report_err=False)
            if ret is False:
                self.make_material_loose()
                ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
                if ret is False:
                    return False
                ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'MATERIAL')
                if ret is False:
                    return False
            self.retrude_process_clear_flag()
        if self.get_filament_sensor_detect():
            error(key_retrude_err4, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            return False
        return True
    def get_box_mode_and_wait(self):
        for num in range(4):
            addr = num + 1
            if self.check_connect(addr):
                self.communication_get_box_state(addr)
                wait_times = 0
                while True:
                    wait_times += 1
                    box_mode = self.box_state.get_Tn_data(addr, 'mode')
                    if box_mode != mode['PRELOADING']:
                        break
                    if wait_times > 60:
                        logging.info('wait_times > 60')
                        break
                    if self.is_shutdown:
                        break
                    logging.info('box mode = %s' % box_mode)
                    self.reactor.pause(self.reactor.monotonic() + 1)
    def box_extrude_material_stage8(self, tnn):
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        for _ in range(self.boxcfg.extrude_material_times):
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 E%.2f F%.2f' % (self.boxcfg.extrude_material_len_for_extruder,
                                                                   self.boxcfg.extrude_material_velocity))
            self.gcode.run_script_from_command('G90')
            self.reactor.pause(self.reactor.monotonic() + 1)
            ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=7,
                                                     extrude=self.boxcfg.extrude_material_len_for_box, report_err=False)
            if ret is False:
                if self.extrude_process_ret_state == 'EXTRUDE_ERR9':
                    for _ in range(5):
                        self.gcode.run_script_from_command('G91')
                        self.gcode.run_script_from_command('G0 E6 F180')
                        self.gcode.run_script_from_command('G90')
                        self.gcode.run_script_from_command('M400')
                        self.reactor.pause(self.reactor.monotonic() + 0.5)
                        self.communication_get_buffer_state(Tnn_content['addr'])
                        buffer_state = self.box_state.get_Tn_inner_data(Tnn_content['addr'], None, uppart='buffer')
                        if buffer_state != 1:
                            return True
                else:
                    logging.warning('[unknown scene] ret: %s, ret_state: %s' % (ret, self.extrude_process_ret_state))
                logging.warning('stage8 return error')
                return False
            self.gcode.run_script_from_command('M400')
            self.reactor.pause(self.reactor.monotonic() + 0.5)
            self.communication_get_buffer_state(Tnn_content['addr'])
            buffer_state = self.box_state.get_Tn_inner_data(Tnn_content['addr'], None, uppart='buffer')
            if buffer_state != 1:
                return True
        logging.warning('buffer is always full')
        return False
    def box_extrude_material_part(self, tnn, retry):
        self.extrude_tnn = tnn
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        retry_index = {'auto_retry_connection': 0, 'auto_retry_filament_sensor': 1,
                       'auto_retry_filament_sensor_second': 2, 'auto_retry_extruder_gear': 3}
        self.extrude_process_stage7_ret = {'ret': None, 'extrude_process_ret_state': None}
        ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=4)
        if ret is False:
            return ret
        timeout = 90
        while timeout > 0:
            logging.info('timeout = %s' % timeout)
            if (timeout & 1) == 0:
                ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=5,
                                                         report_err=False)
                if ret is False:
                    if self.box_state.get_Tn_data(Tnn_content['addr'], 'state') == 'disconnect':
                        self.disable_filament_sensor()
                        self.extrude_process_stage7_flag = False
                        return False
                    if self.extrude_process_ret_state == 'EXTRUDE_ERR7':
                        error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
                        self.box_save.error_tnn['addr'] = Tnn_content['addr']
                        return False
                    elif self.extrude_process_ret_state == 'EXTRUDE_ERR6' or \
                            (self.extrude_process_ret_state == 'EXTRUDE_ERR8'
                             and self.get_filament_sensor_detect() is False):
                        if retry[retry_index['auto_retry_filament_sensor']] == 0:
                            ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_filament_sensor', retry)
                            return ret
                        elif retry[retry_index['auto_retry_filament_sensor']] == 1 and \
                                retry[retry_index['auto_retry_filament_sensor_second']] == 0:
                            ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_filament_sensor_second',
                                                                          retry)
                            return ret
                        elif retry[retry_index['auto_retry_filament_sensor_second']] == 1:
                            error(key_extrude_err2 % (Tnn_content['addr'], Tnn_content['num']), self.gcode,
                                  self.reactor, self.print_stats.state, self.box_save)
                            self.box_save.error_tnn['addr'] = Tnn_content['addr']
                            return False
            if self.extrude_process_stage7_flag:
                logging.info('extrude_process_stage7_ret: %s' % self.extrude_process_stage7_ret)
                self.extrude_process_stage7_flag = False
                ret = self.extrude_process_stage7_ret['ret']
                if ret is False:
                    break
                ret = self.box_extrude_material_stage8(tnn)
                if ret:
                    return True
                if retry[retry_index['auto_retry_extruder_gear']] == 0:
                    ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_extruder_gear', retry)
                    return ret
                else:
                    error(key_extrude_err3 % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor,
                          self.print_stats.state, self.box_save)
                    return False
            self.reactor.pause(self.reactor.monotonic() + 1)
            timeout -= 1
        if timeout <= 0:
            logging.warning('extrude process timeout')
            error(key_extrude_err2 % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor,
                  self.print_stats.state, self.box_save)
            self.box_save.error_tnn['addr'] = Tnn_content['addr']
            return False
        if ret is False and self.extrude_process_ret_state == 'EXTRUDE_ERR9':
            error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            self.box_save.error_tnn['addr'] = Tnn_content['addr']
            return False
        elif ret is False and self.extrude_process_stage7_ret['extrude_process_ret_state'] == 'EXTRUDE_ERR10':
            error(key_extrude_err5, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            self.box_save.error_tnn['addr'] = Tnn_content['addr']
        else:
            logging.warning('[unknown scene] ret: %s, ret_state: %s' % (ret, self.extrude_process_ret_state))
        return False
    def box_extrude_material(self, tnn):
        if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
            self.box_state.update_tn_save_data('last_cmd', last_cmd=tnn, save=True)
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        self.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
        if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
            for addr in range(1, 5):
                if self.check_connect(addr):
                    self.communication_tighten_up_enable(addr, 'DISABLE')
        y_pos = self.toolhead.get_position()[1]
        if y_pos < self.boxcfg.safe_pos_y:
            self.go_to_extrude_pos()
        last_cmd = self.box_save.last_cmd_tmp if self.box_save.last_cmd is None else self.box_save.last_cmd
        current_cmd = tnn
        if self.is_material_available(tnn) is False:
            error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor,
                  self.print_stats.state, self.box_save)
            self.box_save.recode_err('filament_err', last_cmd, tnn, addr=Tnn_content['addr'],
                                     filament_sensor_enable=False)
            return False
        velocity, _ = self.get_flush_velocity(last_cmd, tnn)
        _, _, flush_temp = self.get_flush_temp(last_cmd, tnn)
        if last_cmd is None and self.remain_material.type is None:
            self.quickly_wait_heating(240)
        else:
            if (self.printer.lookup_object('virtual_sdcard').gcode_metadata
                    and self.printer.lookup_object('virtual_sdcard').gcode_metadata['metadata']['model_info'][
                        'multicolor_method'] == 0) or not self.toolhead.extruder.get_heater().can_extrude:
                self.quickly_wait_heating(flush_temp)
        ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=0, report_err=False)
        if ret is False:
            ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_connection', [0, 0, 0, 0])
            if ret is False:
                return ret
        self.box_state.modify_Tn_data(Tnn_content['addr'],
                                      str(int(self.box_state.get_Tn_data(Tnn_content['addr'], 'change_color_num',
                                                                         Tnn_content['num'])) + 1),
                                      'change_color_num',
                                      Tnn_content['num'])
        self.enable_filament_sensor()
        self.disable_heart_process(tnn)
        ret = self.box_extrude_material_part(tnn, [0, 0, 0, 0])
        self.enable_heart_process(tnn)
        self.disable_filament_sensor()
        if ret is False:
            if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
                for addr in range(1, 5):
                    if self.check_connect(addr):
                        self.communication_tighten_up_enable(addr, 'ENABLE')
            return False
        ret = self.communication_set_box_mode(Tnn_content['addr'], 'PRINT', Tnn_content['num'])
        if ret is False:
            return ret
        if self.printer.lookup_object('virtual_sdcard').gcode_metadata \
                and self.printer.lookup_object('virtual_sdcard').gcode_metadata['metadata']['model_info'][
                    'multicolor_method'] == 1 \
                and last_cmd is None and self.remain_material.type is None:
            self.gcode.run_script_from_command('M106 P0 S50')
            self.gcode.run_script_from_command('M400')
            self.check_and_extrude(90, velocity[0] * 0.5)
            self.nozzle_clean(circle=False)
            self.go_to_extrude_pos()
            self.quickly_wait_heating(flush_temp)
        if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
            for addr in range(1, 5):
                if self.check_connect(addr):
                    self.communication_tighten_up_enable(addr, 'ENABLE')
        self.box_save.last_cmd = tnn
        self.update_filament_pos(tnn, tnn)
        self.box_state.Tn_data['filament'] = 1
        return True
    def extruder_extrude(self, tnn):
        if self.box_state.get_Tn_data(0, 0, uppart='filament_useup'):
            self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
        return True
    def material_flush(self, length, velocity, temp, max_temp=None, percent=None, tnn=None):
        ret = self.Tn_Extrude(length, velocity, temp, max_temp, percent, tnn)
        if ret is False:
            self.box_state.clear_e_err()
            return False
        self.move_to_safe_pos()
        self.box_save.restore_fan()
        return True
    def power_loss_restore(self):
        enable = None
        data = {}
        if os.path.exists(self.box_state.tn_save_data_path):
            try:
                with open(self.box_state.tn_save_data_path, 'r') as file:
                    data = json.load(file)
            except Exception as err:
                logging.error(err)
            if data is None:
                logging.warning('data is None')
                return
            enable = data.get('enable', None)
            tnn_map = data.get('tnn_map', {})
            last_cmd = data.get('last_cmd', None)
            logging.info('enable = %s, map = %s, last_cmd = %s' % (enable, tnn_map, last_cmd))
            if enable is not None:
                if enable == 1 or enable == 0:
                    self.gcode.run_script_from_command('BOX_ENABLE_CFS_PRINT ENABLE=%s' % enable)
            if len(tnn_map) != 0:
                for tnn in self.box_state.Tnn_map:
                    self.box_state.Tnn_map[tnn] = tnn_map[tnn]
                logging.info('Tnn_map: %s' % self.box_state.Tnn_map)
            if last_cmd is not None:
                self.box_save.last_cmd = last_cmd
        else:
            logging.warning('file not exist')
    def power_loss_clean(self):
        if os.path.exists(self.box_state.tn_save_data_path):
            try:
                with open(self.box_state.tn_save_data_path, 'r') as file:
                    data = json.load(file)
            except Exception as err:
                logging.error(err)
            if data is None:
                logging.warning('data is None')
                return
            enable = data.get('enable', None)
            tnn_map = data.get('tnn_map', {})
            last_cmd = data.get('last_cmd', None)
            if enable is not None:
                del data['enable']
            if len(tnn_map) != 0:
                del data['tnn_map']
            if last_cmd is not None:
                del data['last_cmd']
            try:
                with open(self.box_state.tn_save_data_path, 'w') as file:
                    json.dump(data, file)
            except Exception as err:
                logging.error(err)
            logging.info('clean the data of power loss')
        else:
            logging.warning('file not exist')
    def filament_conflict_check(self, print_type):
        extruder_filament = self.get_filament_sensor_detect()
        five_way_filament = self.get_five_way_sensor_detect()
        is_filament_conflict = False
        if print_type == 'cfs':
            if five_way_filament is False and extruder_filament:
                is_filament_conflict = True
        if print_type == 'rack' and five_way_filament is True:
            is_filament_conflict = True
        return is_filament_conflict, extruder_filament, five_way_filament
    def update_Tnn_map(self):
        logging.info('update_Tnn_map')
        index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
        same_tnn_list = []
        last_cmd = self.box_save.last_cmd
        Tnn_content = self.box_state.get_Tnn_content(last_cmd)
        type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
        color = self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
        same_material_list = self.box_state.get_Tn_data(0, 0, num=0, uppart='same_material')
        for i in range(len(same_material_list)):
            if same_material_list[i][index_map['material_type']] == type and \
                   same_material_list[i][index_map['color_value']].lower() == color.lower():
                same_tnn_list = same_material_list[i][index_map['tnn']]
        logging.info('same_material_list: %s, same_tnn_list: %s' % (same_material_list, same_tnn_list))
        if len(same_tnn_list) < 1:
            logging.warning('same_tnn_list len smaller than 2')
            return
        next_tnn = None
        for i in range(len(same_tnn_list)):
            tnn_tmp = same_tnn_list[0]
            if self.is_material_available(tnn_tmp):
                next_tnn = tnn_tmp
                break
        if next_tnn is None:
            logging.warning('next_tnn is None')
            return
        for vtnn, tnn in self.box_state.get_Tnn_map().items():
            if tnn == last_cmd:
                self.gcode.run_script_from_command('BOX_MODIFY_TN %s=%s' % (vtnn, next_tnn))
    def is_use_ending_material_flush(self, **recode_err):
        logging.info('is use ending material')
        self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
        self.gcode.run_script_from_command('M400')
        ret = self.extrusion_all_materials()
        if ret is False:
            self.box_save.clear_err()
            self.box_state.clear_e_err()
            self.box_save.recode_err(**recode_err)
            return False
        last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
        self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
        material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor',
                                                           subpart='material')
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
            self.box_state.modify_Tn_data(last_Tnn_content['addr'], 'none', 'vender', last_Tnn_content['num'])
            self.box_state.update_same_material_list()
            self.update_Tnn_map()
            self.update_filament_pos(self.box_save.last_cmd, None)
        self.is_use_ending_material = False
        self.box_save.box_filament_err = False
        self.box_save.clear_err()
        self.box_save.last_cmd_tmp = self.box_save.last_cmd
        self.box_save.last_cmd = None
        return True
    def filament_err_tighten_up_event(self, eventtime):
        logging.info('filament_err_tighten_up_event')
        if self.box_save.last_cmd is None:
            logging.warning('last_cmd is None')
            return
        tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
        num_map = {'A': 1, 'B': 2, 'C': 4, 'D': 8}
        while not self.printer.is_shutdown():
            self.communication_get_filament_sensor_state(tnn_content['addr'], 'CONNECTIONS')
            connections_status = self.box_state.get_Tn_inner_data(tnn_content['addr'], 'filament_sensor',
                                                                  subpart='connections')
            if connections_status & num_map[tnn_content['num']] == 0:
                extrude = self.toolhead.get_position()[3]
                logging.info('extrude = %s' % extrude)
                while self.toolhead.get_position()[3] - extrude < 120:
                    logging.info('E pos: %s' % self.toolhead.get_position()[3])
                    if self.printer.is_shutdown():
                        return
                    self.reactor.pause(self.reactor.monotonic() + 3.0)
                self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
                self.communication_tighten_up_enable(tnn_content['addr'], 'ENABLE')
                break
            self.reactor.pause(self.reactor.monotonic() + 5)
        else:
            return
        while not self.printer.is_shutdown():
            if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
                logging.info('state: %s' % self.print_stats.state)
                return
            if self.heart_process_enable[tnn_content['addr'] - 1]:
                self.communication_get_filament_sensor_state(tnn_content['addr'], 'MATERIAL')
            material_status = self.box_state.get_Tn_inner_data(tnn_content['addr'], 'filament_sensor',
                                                               subpart='material')
            if material_status & num_map[tnn_content['num']] \
                    and self.box_state.get_Tn_data(tnn_content['addr'], 'vender', tnn_content['num']) != 'none':
                self.communication_tighten_up_enable(tnn_content['addr'], 'DISABLE')
                self.box_state.Tn_data['filament'] = 1
                return
            self.reactor.pause(self.reactor.monotonic() + 5)
    def break_move_to_cut(self):
        self.gcode.run_script_from_command('M400')
        if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            self.gcode.run_script_from_command('G28 X Y')
            self.gcode.run_script_from_command('BED_MESH_CLEAR')
        if self.get_filament_sensor_detect() is False:
            return True
        src_pos_x = self.toolhead.get_position()[0]
        self.gcode.respond_info('src_pos_x = %.2f' % src_pos_x)
        if self.cut.state() is False:
            error(key_cutter_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            return False
        for cut_cycle_index in range(3):
            self.gcode.run_script_from_command('G0 X%.2f' % self.boxcfg.cut_pos_x)
            self.gcode.run_script_from_command('G0 X%.2f' % (self.boxcfg.cut_pos_x + self.boxcfg.cut_push_rod))
            self.gcode.run_script_from_command('M400')
            if self.toolhead.extruder.get_heater().can_extrude and cut_cycle_index == 0:
                ret = self.check_and_extrude(-2, 360)
                if ret is False:
                    logging.warning('extrude err')
                    return False
            if self.cut.cut_present:
                self.gcode.respond_info('[box] cut to return OK')
                break
            cycle_time = 0
            for _ in range(3):
                self.reactor.pause(self.reactor.monotonic() + 1)
                if self.cut.cut_present:
                    break
                cycle_time += 1
            if cycle_time < 3:
                self.gcode.respond_info('[box] cut to return_3 OK')
                break
            if self.cut.cut_present:
                break
            self.cut.cut_return_failed += 1
            self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
            cut_cycle_index += 1
        if cut_cycle_index >= 3:
            self.gcode.respond_info('[box] cut to return failed')
            cut_cycle_index = 0
        if self.cut.state() is False:
            error(key_cut_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
            return False
        if self.toolhead.extruder.get_heater().can_extrude:
            ret = self.check_and_extrude(3, 300, wait=False)
            if ret is False:
                logging.warning('extrude err')
                return False
            ret = self.check_and_extrude(-3, 300, wait=False)
            if ret is False:
                logging.warning('extrude err')
                return False
        return True
    def break_box_extruder_retrude(self, length):
        last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
        self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
        ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'],
                                                 'BUFFER')
        if ret is False:
            self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
            return
        ret = self.check_and_extrude(length, 300, wait=False)
        if ret is False:
            logging.warning('extrude err')
            return False

class MultiColorMeterialBoxWrapper:
    error = BoxError
    def __init__(self, config):
        self.config = config
        self.printer = config.get_printer()
        self.reactor = self.printer.get_reactor()
        self.gcode = self.printer.lookup_object('gcode')
        self.webhooks = self.printer.lookup_object('webhooks')
        self.load_ai = None
        self.parse = ParseData()
        self.box_state = BoxState()
        self.box_action = BoxAction(config, self.box_state)
        self.webhooks.register_endpoint('filament_conflict_check', self.filament_conflict_check)
        self.webhooks.register_endpoint('filament_state_get', self.box_filament_state_get)
        self.gcode.register_command('BOX_CUT_STATE', self.cmd_cut_state)
        self.gcode.register_command('BOX_SEND_DATA', self.cmd_send_data)
        self.gcode.register_command('BOX_COMMUNICATION_TEST', self.cmd_communication_test)
        self.gcode.register_command('BOX_MODIFY_TN', self.cmd_modify_Tnn_map)
        self.gcode.register_command('BOX_MODIFY_TN_DATA', self.cmd_modify_Tn_data)
        self.gcode.register_command('BOX_MODIFY_TN_INNER_DATA', self.cmd_modify_Tn_inner_data)
        self.printer.register_event_handler('klippy:ready', self.find_objs)
        for Tnn in self.box_state.Tnn_map:
            setattr(self, 'cmd_' + Tnn, self.generate_Tnn_func(Tnn))
            self.gcode.register_command(Tnn, getattr(self, 'cmd_' + Tnn))
        for Tn in self.box_state.Tn_map:
            setattr(self, 'cmd_' + Tn, self.generate_Tn_func(Tn))
            self.gcode.register_command(Tn, getattr(self, 'cmd_' + Tn))
        self.gcode.register_command('BOX_CREATE_CONNECT', self.cmd_create_connect)
        self.gcode.register_command('BOX_EXTRUDE_PROCESS', self.cmd_extrude_process)
        self.gcode.register_command('BOX_RETRUDE_PROCESS', self.cmd_retrude_process)
        self.gcode.register_command('BOX_CTRL_CONNECTION_MOTOR_ACTION', self.cmd_ctrl_connection_motor_action)
        self.gcode.register_command('BOX_GET_FILAMENT_SENSOR_STATE', self.cmd_get_filament_sensor_state)
        self.gcode.register_command('BOX_SET_BOX_MODE', self.cmd_set_box_mode)
        self.gcode.register_command('BOX_GET_BUFFER_STATE', self.cmd_get_buffer_state)
        self.gcode.register_command('BOX_GET_RFID', self.cmd_get_rfid)
        self.gcode.register_command('BOX_GET_REMAIN_LEN', self.cmd_get_remain_len)
        self.gcode.register_command('BOX_GET_BOX_STATE', self.cmd_get_box_state)
        self.gcode.register_command('BOX_GET_BOX_MODE', self.cmd_get_box_mode)
        self.gcode.register_command('BOX_SET_PRE_LOADING', self.cmd_set_pre_loading)
        self.gcode.register_command('BOX_MEASURING_WHEEL', self.cmd_measuring_wheel)
        self.gcode.register_command('BOX_TIGHTEN_UP_ENABLE', self.cmd_tighten_up_enable)
        self.gcode.register_command('BOX_NOZZLE_CLEAN', self.cmd_nozzle_clean)
        self.gcode.register_command('BOX_MOVE_TO_SAFE_POS', self.cmd_move_to_safe_pos)
        self.gcode.register_command('BOX_TN_EXTRUDE', self.cmd_Tn_Extrude)
        self.gcode.register_command('BOX_BLOW', self.cmd_blow)
        self.gcode.register_command('BOX_GET_FLUSH_LEN', self.cmd_get_flush_len)
        self.gcode.register_command('BOX_GO_TO_EXTRUDE_POS', self.cmd_go_to_extrude_pos)
        self.gcode.register_command('BOX_MOVE_TO_CUT', self.cmd_move_to_cut)
        self.gcode.register_command('BOX_SAVE_FAN', self.cmd_save_fan)
        self.gcode.register_command('BOX_RESTORE_FAN', self.cmd_restore_fan)
        self.gcode.register_command('BOX_END', self.cmd_box_end)
        self.gcode.register_command('BOX_ERROR_RESUME_PROCESS', self.cmd_error_resume_process)
        self.gcode.register_command('BOX_CUT_MATERIAL', self.cmd_cut_material)
        self.gcode.register_command('BOX_SET_TEMP', self.cmd_set_temp)
        self.gcode.register_command('BOX_MODE_WAIT', self.cmd_box_mode_wait)
        self.gcode.register_command('BOX_RETRUDE_MATERIAL', self.cmd_box_retrude_material)
        self.gcode.register_command('BOX_EXTRUDE_MATERIAL', self.cmd_box_extrude_material)
        self.gcode.register_command('BOX_EXTRUDER_EXTRUDE', self.cmd_extruder_extrude)
        self.gcode.register_command('BOX_MATERIAL_FLUSH', self.cmd_material_flush)
        self.gcode.register_command('BOX_MATERIAL_CHANGE_FLUSH', self.cmd_material_change_flush)
        self.gcode.register_command('BOX_RETRUDE_MATERIAL_WITH_TNN', self.cmd_retrude_material_with_tnn)
        self.gcode.register_command('BOX_EXTRUDE_2_PROCESS', self.cmd_extrude2_process)
        self.gcode.register_command('BOX_GET_VERSION_SN', self.cmd_get_version_sn)
        self.gcode.register_command('BOX_GET_HARDWARE_STATUS', self.cmd_get_hardware_status)
        self.gcode.register_command('BOX_GENERATE_FLUSH_ARRAY', self.cmd_generate_flush_array)
        self.gcode.register_command('BOX_SHOW_TNN_INNER_DATA', self.cmd_show_Tnn_data)
        self.gcode.register_command('BOX_ENABLE_AUTO_REFILL', self.cmd_set_enable_auto_refill)
        self.gcode.register_command('BOX_CHECK_MATERIAL_REFILL', self.cmd_check_material_refill)
        self.gcode.register_command('BOX_TNN_RETRY_PROCESS', self.cmd_Tnn_retry_process)
        self.gcode.register_command('BOX_ERROR_CLEAR', self.cmd_error_clear)
        self.gcode.register_command('BOX_START_PRINT', self.cmd_box_start_print)
        self.gcode.register_command('BOX_END_PRINT', self.cmd_box_end_print)
        self.gcode.register_command('BOX_ENABLE_CFS_PRINT', self.cmd_box_enable_CFS_print)
        self.gcode.register_command('BOX_POWER_LOSS_RESTORE', self.cmd_power_loss_restore)
        self.gcode.register_command('BOX_UPDATE_SAME_MATERIAL_LIST', self.cmd_update_same_material_list)
        self.gcode.register_command('BOX_SET_CURRENT_BOX_IDLE_MODE', self.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE)
        self.gcode.register_command('BOX_EXTRUSION_ALL_MATERIALS', self.cmd_extrusion_all_materials)
        self.gcode.register_command('BOX_DISABLE_HEART_PROCESS', self.cmd_disable_heart_process)
        self.gcode.register_command('BOX_ENABLE_HEART_PROCESS', self.cmd_enable_heart_process)
        self.gcode.register_command('BOX_GET_GCODE_USED_TNN', self.cmd_get_gcode_used_tnn)
        self.gcode.register_command('BOX_FIRST_POWER_ON_PRELOAD', self.cmd_first_power_on_preload)
        self.test = None
        self.gcode.register_command('BOX_TEST_MAKE_ERROR', self.cmd_make_error)
        self.gcode.register_command('BOX_SHOW_ERROR', self.cmd_show_error)
        self.gcode.register_command('BOX_SHOW_FLUSH_LIST', self.cmd_show_flush_list)
        if self.box_action.cut.switch_pin:
            self.gcode.register_command('BOX_CUT_HALL_ZERO', self.cmd_hall_zero)
            self.gcode.register_command('BOX_CUT_HALL_TEST', self.cmd_hall_test)
        self.gcode.register_command('BOX_GET_FLUSH_VELOCITY_TEST', self.cmd_get_flush_velocity_test)
        self.printer.register_event_handler('box:handle_motor_extruder_error', self.box_state.e_err_set)
        self.printer.register_event_handler('box:clear_box_color_count', self.box_state.clear_color_count)
        self.printer.register_event_handler('box:command_error', partial(self.error.handle_event, self))
        self.gcode.register_command('CR_BOX_PRE_OPT', self.cmd_CR_BOX_PRE_OPT)
        self.gcode.register_command('CR_BOX_CUT', self.cmd_CR_BOX_CUT)
        self.gcode.register_command('CR_BOX_RETRUDE', self.cmd_CR_BOX_RETRUDE)
        self.gcode.register_command('CR_BOX_EXTRUDE', self.cmd_CR_BOX_EXTRUDE)
        self.gcode.register_command('CR_BOX_WASTE', self.cmd_CR_BOX_WASTE)
        self.gcode.register_command('CR_BOX_FLUSH', self.cmd_CR_BOX_FLUSH)
        self.gcode.register_command('CR_BOX_END_OPT', self.cmd_CR_BOX_END_OPT)
        self.gcode.register_command('CR_BOX_PRE_OPT_EXTRA', self.cmd_CR_BOX_PRE_OPT_EXTRA)
        self.gcode.register_command('CR_BOX_END_OPT_EXTRA', self.cmd_CR_BOX_END_OPT_EXTRA)
        self.gcode.register_command('BOX_SET_DRY_MODE', self.cmd_BOX_SET_DRY_MODE)
        self.gcode.register_command('BOX_GET_DRY_MODE', self.cmd_BOX_GET_DRY_MODE)
        self.gcode.register_command('BOX_AUTO_SET_DRY_MODE', self.cmd_BOX_SET_AUTO_DRY_MODE)
        self.gcode.register_command('BOX_SET_AUTO_HUMIDITY_MODE', self.cmd_BOX_SET_AUTO_HUMIDITY_MODE)
        self.gcode.register_command('BOX_PAUSE_DRY', self.cmd_BOX_PAUSE_DRY)
        self.gcode.register_command('BOX_CONTINUE_DRY', self.cmd_CONTINUE_PAUSE_DRY)
    def filament_conflict_check(self, web_request):
        print_type = web_request.get('printing_method', 'cfs')
        conflict, extruder, five_way = self.box_action.filament_conflict_check(print_type)
        check_result = {'conflict': conflict, 'extruder': extruder, 'five_way': five_way}
        web_request.send(check_result)
    def stats(self, eventtime):
        last_cmd = self.box_action.box_save.last_cmd
        if last_cmd:
            last_Tnn_content = self.box_state.get_Tnn_content(last_cmd)
            if self.box_state.get_Tn_data(last_Tnn_content['addr'], 'state') == 'connect' \
                    and not self.box_action.Tn_action_flag:
                self.box_action.communication_measuring_wheel(last_Tnn_content['addr'], 'GET')
                measuring_wheel = self.box_state.get_Tn_data(last_Tnn_content['addr'], 'measuring_wheel')
                return (False, f'box: addr={last_Tnn_content["addr"]} measuring_wheel={measuring_wheel}')
        return (True, '')
    def box_filament_state_get(self, web_request):
        state = {}
        for addr in range(1, 5):
            if self.box_action.check_connect(addr):
                self.box_action.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
                self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
                connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
                material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
                TN = 'T%d' % addr
                state.update({TN: {'material': material_status, 'connections': connections_status}})
        web_request.send(state)
    def cmd_get_flush_velocity_test(self, gcmd):
        last_tnn = gcmd.get('LAST')
        next_tnn = gcmd.get('NEXT')
        self.box_action.get_flush_velocity(last_tnn, next_tnn)
    def has_flushing_sign(self):
        return self.box_action.has_flushing_sign()
    def find_objs(self):
        self.load_ai = self.printer.lookup_object('load_ai', None)
        self.box_action.find_objs()
        self.box_action.box_save.find_objs()
        self.printer.send_event('box:ready')
        self.reactor.register_callback(self.heart_process)
        if self.box_action.boxcfg.cut_pos_x > self.box_action.boxcfg.pre_cut_cal_pos_x \
                or self.box_action.boxcfg.cut_pos_x < self.config.getsection('stepper_x').getfloat('position_min'):
            self.gcode.respond_raw(key_cut_pos_err % self.box_action.boxcfg.cut_pos_x)
            logging.warning(key_cut_pos_err % self.box_action.boxcfg.cut_pos_x)
    def generate_Tnn_func(self, tnn):
        def function(gcmd):
            if self.box_action.box_state.Tn_data['enable'] == 0:
                return
            if self.box_state.Tn_data['state'] != 'connect':
                return
            if self.box_state.Tn_data[self.box_state.Tnn_map[tnn][:2]]['state'] != 'connect':
                logging.warning('addr[%s] is not connected' % self.box_state.Tnn_map[tnn][:2])
                return
            self.Tn_action(tnn)
        return function
    def generate_Tn_func(self, tn):
        def function(gcmd):
            if self.box_action.box_state.Tn_data['enable'] == 0:
                return
            if self.box_state.Tn_data['state'] != 'connect':
                return
            self.box_action.Tn_action_flag = True
            vtnn = self.box_state.Tn_map[tn]
            tnn = self.box_state.Tnn_map[vtnn]
            if self.box_state.Tn_data[tnn[:2]]['state'] != 'connect':
                logging.warning('addr[%s] is not connected' % tnn[:2])
                return
            self.Tn_action(vtnn)
            self.box_action.Tn_action_flag = False
        return function
    def diff_cfs_and_cfs_pro_status(self, status):
        try:
            for tnn in ('T1', 'T2', 'T3', 'T4'):
                communication_addr = int(tnn[1])
                box_type = self.box_action.box_state.get_Tn_data(communication_addr, 'type', log=False)
                if box_type != 'CFS-Pro':
                    status[tnn].pop('ac', None)
                    status[tnn].pop('material_bin_status', None)
        except Exception as e:
            logging.info(f'diff_cfs_and_cfs_pro_status error: {e}')
        return status
    def get_status(self, eventime):
        res = copy.deepcopy(self.box_state.Tn_data)
        res = self.diff_cfs_and_cfs_pro_status(res)
        return res
    def cmd_set_temp(self, gcmd):
        if self.box_action.box_save.error is not None:
            logging.warning('skip BOX_SET_TEMP due to error: %s' % self.box_action.box_save.error)
            return
        self.box_action.set_temp()
    def cmd_cut_material(self, gcmd):
        ret = self.box_action.cut_material()
        if ret:
            return
        self.box_action.set_cool_temp()
        self.box_action.box_save.recode_err('macro_cut_err')
        if self.box_state.extrude_err:
            self.box_state.clear_e_err()
        else:
            cmd = gcmd.get_commandline()
            self.box_action.box_save.error_next_macro.append(cmd)
    def cmd_hall_zero(self, gcmd):
        self.box_action.cut_hall_zero()
    def cmd_hall_test(self, gcmd):
        self.box_action.cut_hall_test()
    def cmd_box_mode_wait(self, gcmd):
        self.box_action.get_box_mode_and_wait()
    def cmd_box_retrude_material(self, gcmd):
        if self.box_action.box_save.error is None:
            ret = self.box_action.box_retrude_material()
            if ret:
                self.box_action.set_cool_temp()
                return
            self.box_action.set_cool_temp()
            self.box_action.box_save.recode_err('macro_retrude_err')
        cmd = gcmd.get_commandline()
        self.box_action.box_save.error_next_macro.append(cmd)
    def cmd_box_extrude_material(self, gcmd):
        if self.box_action.box_save.error is None:
            logging.info('gcmd: %s' % gcmd.get_command_parameters())
            tnn = gcmd.get_command_parameters().get('TNN')
            logging.info('tnn: %s' % tnn)
            if tnn is not None and tnn not in self.box_action.box_state.Tnn_map:
                logging.warning('TNN[%s] not in Tnn gcode' % tnn)
                return
            ret = self.box_action.box_extrude_material(tnn)
            if ret:
                return
            self.box_action.set_cool_temp()
            self.box_action.box_save.recode_err('macro_box_extrude_err', tnn=tnn)
        cmd = gcmd.get_commandline()
        self.box_action.box_save.error_next_macro.append(cmd)
    def cmd_extruder_extrude(self, gcmd):
        if self.box_action.box_save.error is None:
            tnn = gcmd.get_command_parameters().get('TNN')
            logging.info('tnn: %s' % tnn)
            if tnn is not None and tnn not in self.box_action.box_state.Tnn_map:
                logging.warning('TNN[%s] not in Tnn gcode' % tnn)
                return
            ret = self.box_action.extruder_extrude(tnn)
            if ret:
                return
            self.box_action.set_cool_temp()
            self.box_action.box_save.recode_err('macro_extruder_extrude_err', tnn=tnn)
        cmd = gcmd.get_commandline()
        self.box_action.box_save.error_next_macro.append(cmd)
    def cmd_material_flush(self, gcmd):
        velocity = None
        percent = None
        length = gcmd.get_int('LEN', self.box_action.boxcfg.Tn_extrude, minval=0, maxval=200)
        try:
            velocity = [int(i) for i in gcmd.get_command_parameters().get('VELOCITY').strip().split(',')]
        except Exception as err:
            self.gcode.respond_info('warning: get velocity failed, velocity: %s' % velocity)
            velocity = self.box_action.boxcfg.Tn_extrude_velocity
        min_temp = self.box_action.toolhead.extruder.get_heater().min_extrude_temp
        max_temp = self.box_action.toolhead.extruder.get_heater().max_temp
        logging.info('hys: min_temp = %s, max_temp = %s' % (min_temp, max_temp))
        temp = gcmd.get_int('TEMP', self.box_action.boxcfg.Tn_extrude_temp, minval=min_temp, maxval=max_temp)
        try:
            percent = [int(i) for i in gcmd.get_command_parameters().get('PERCENT').strip().split(',')]
        except Exception as err:
            self.gcode.respond_info('warning: get percent failed, percent: %s' % percent)
            percent = self.box_action.boxcfg.Tn_extrude_percent
        # Stock passes percent fourth, into material_flush's max_temp.
        self.box_action.material_flush(length, velocity, temp, percent)
        ret = self.box_action.check_and_extrude(-5, 360)
        if ret is False:
            self.box_state.clear_e_err()
    def cmd_material_change_flush(self, gcmd):
        if self.box_action.box_save.error is None:
            last_tnn = gcmd.get_command_parameters().get('LAST_TNN')
            tnn = gcmd.get_command_parameters().get('TNN')
            if last_tnn is None:
                last_tnn = self.box_action.box_save.last_cmd_tmp
            if tnn is None:
                if self.box_action.box_save.last_cmd is None:
                    logging.warning('tnn and last_cmd are None')
                tnn = self.box_action.box_save.last_cmd
            if (tnn is not None and tnn not in self.box_action.box_state.Tnn_map) or \
                    (last_tnn is not None and last_tnn not in self.box_action.box_state.Tnn_map):
                logging.warning('TNN[%s] or LAST_TNN[%s] not in Tnn gcode' % (tnn, last_tnn))
                return
            ret = self.material_change_flush(last_tnn, tnn)
            if ret:
                self.box_action.set_cool_temp()
                return
            self.box_action.set_cool_temp()
            self.box_action.box_save.recode_err('macro_flush_err')
        cmd = gcmd.get_commandline()
        self.box_action.box_save.error_next_macro.append(cmd)
    def get_flush_length_from_gcode(self, last_tnn, current_tnn):
        logging.info('flush; last_tnn: %s, current_tnn: %s' % (last_tnn, current_tnn))
        sdcard = self.printer.lookup_object('virtual_sdcard')
        flush_para = sdcard.get_gcode_flush_para()
        if flush_para is None:
            logging.warning('Error in getting flushing parameters')
            return None
        logging.info('flush_para: %s' % flush_para)
        flush_multiplier = flush_para['flush_multiplier']
        if flush_multiplier is None:
            flush_multiplier = 1
        flush_volumes_matrix = flush_para['flush_volumes_matrix']
        if flush_volumes_matrix is None or len(flush_volumes_matrix) < 2:
            logging.warning('gcode has no flush parameters')
            return None
        material_quantity = math.sqrt(len(flush_volumes_matrix))
        if material_quantity.is_integer() is False:
            logging.warning('flushing parameter format is abnormal')
            return None
        logging.info('material_quantity: %d' % material_quantity)
        flush_array = np.array(flush_volumes_matrix)
        flush_data_matrix = flush_array.reshape(int(material_quantity), int(material_quantity))
        for tn, vtnn in self.box_state.Tn_map.items():
            if last_tnn == self.box_state.Tnn_map[vtnn]:
                last_tnn = int(tn[1:])
                break
        if not isinstance(last_tnn, int) or last_tnn >= material_quantity:
            logging.warning('The box address does not comply with the rules, last_tnn: %s' % last_tnn)
            return None
        for tn, vtnn in self.box_state.Tn_map.items():
            if current_tnn == self.box_state.Tnn_map[vtnn]:
                current_tnn = int(tn[1:])
                break
        if not isinstance(current_tnn, int) or current_tnn >= material_quantity:
            logging.warning('The box address does not comply with the rules, current_tnn: %s' % current_tnn)
            return None
        flush_volume = flush_data_matrix[last_tnn][current_tnn]
        flush_len = self.box_action.material_volume_to_length(flush_volume) * flush_multiplier
        self.gcode.respond_info('flush_volume: %f, flush_len: %f' % (flush_volume, flush_len))
        return flush_len
    def is_different_type_material(self, last_tnn, current_tnn):
        last_material_type = self.box_action.get_material_type(last_tnn, type=self.box_action.remain_material.type)
        current_material_type = self.box_action.get_material_type(current_tnn)
        if last_material_type is None or current_material_type is None:
            return False
        if last_material_type not in current_material_type and current_material_type not in last_material_type:
            return True
        last_temp = self.box_action.get_material_target_temp(tnn=last_tnn, type=self.box_action.remain_material.type)
        current_temp = self.box_action.get_material_target_temp(tnn=current_tnn)
        if abs(last_temp - current_temp) > 10:
            return True
        return False
    def get_flush_len(self, last_tnn, current_tnn):
        ignore_ops = ['-1', 'none', 'unknown']
        coefficient = 1
        if last_tnn is None and self.box_action.remain_material.color is None:
            logging.info('last_tnn is none and save color is none')
            return self.box_action.boxcfg.Tn_extrude
        if self.box_action.print_stats.state == 'printing' and last_tnn is not None:
            logging.info('Try to get the resize length from the file')
            flush_len = self.get_flush_length_from_gcode(last_tnn, current_tnn)
            current_tnn_content = self.box_state.get_Tnn_content(current_tnn)
            last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
            if flush_len is not None:
                if self.is_different_type_material(last_tnn, current_tnn):
                    coefficient = 2
                    logging.info('different material type')
                    if flush_len * coefficient > self.box_action.boxcfg.diff_material_type_min_flush_len:
                        return flush_len * coefficient
                    else:
                        logging.info('different material type min flush len')
                        return self.box_action.boxcfg.diff_material_type_min_flush_len
                if flush_len * coefficient < \
                        self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length:
                    return self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length
                return flush_len * coefficient
        current_tnn_content = self.box_state.get_Tnn_content(current_tnn)
        tmp = self.box_action.remain_material.color
        if tmp is None or tmp in ignore_ops:
            logging.info('scv(last_tnn: %s) is ignore' % last_tnn)
            return self.box_action.boxcfg.Tn_extrude
        hex_pairs = [tmp[j:j + 2] for j in range(1, len(tmp), 2)]
        scv = [int(pair, 16) for pair in hex_pairs]
        tmp = self.box_state.get_Tn_data(current_tnn_content['addr'], 'color_value', current_tnn_content['num'])
        if tmp is None or tmp in ignore_ops:
            logging.info('tcv(last_tnn: %s) is ignore' % current_tnn)
            return self.box_action.boxcfg.Tn_extrude
        hex_pairs = [tmp[j:j + 2] for j in range(1, len(tmp), 2)]
        tcv = [int(pair, 16) for pair in hex_pairs]
        flush_len = self.box_action.get_flush_len(scv, tcv)
        if flush_len is None:
            logging.warning('[warning] do not get flush_len check the color_value of last_tnn(%s) and current(%s)'
                            % (last_tnn, current_tnn))
            return self.box_action.boxcfg.Tn_extrude
        if self.is_different_type_material(last_tnn, current_tnn):
            coefficient = 2
            self.gcode.respond_info('different material type')
            if flush_len * coefficient > self.box_action.boxcfg.diff_material_type_min_flush_len:
                self.gcode.respond_info('flush_len: %f' % (flush_len * coefficient))
                return flush_len * coefficient
            else:
                logging.info('different material type min flush len')
                return self.box_action.boxcfg.diff_material_type_min_flush_len
        self.gcode.respond_info('flush_len: %f' % (flush_len * coefficient))
        if flush_len * coefficient < \
                self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length:
            return self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length
        return flush_len * coefficient
    def material_change_flush(self, last_tnn, tnn):
        self.gcode.run_script_from_command('M106 P0 S50')
        self.gcode.run_script_from_command('M400')
        flush_len = self.get_flush_len(last_tnn, tnn)
        flush_velocity, flush_percent = self.box_action.get_flush_velocity(last_tnn, tnn)
        last_temp, next_temp, flush_temp = self.box_action.get_flush_temp(last_tnn, tnn)
        last_max_temp, next_max_temp, flush_max_temp = self.box_action.get_flush_max_temp(last_tnn, tnn)
        self.box_action.quickly_wait_heating(flush_temp)
        if last_temp >= next_temp:
            ret = self.box_action.material_flush(flush_len, flush_velocity, flush_temp, flush_max_temp, flush_percent,
                                                 tnn)
        else:
            ret = self.box_action.material_flush(flush_len, flush_velocity, flush_temp, flush_temp, flush_percent, tnn)
        if ret is False:
            return False
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        self.box_action.remain_material.save(
            color=self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num']),
            type=self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num']))
        self.gcode.run_script_from_command('M104 S%d' % next_temp)
        return True
    def flush_material(self, velocity=300):
        self.box_action.go_to_extrude_pos()
        speed = velocity
        if self.box_action.remain_material:
            speed = self.box_action.get_material_max_extrusion_speed(type=self.box_action.remain_material.type)
            speed = speed * 60 * 0.8 if speed else velocity
        flush_length = self.box_action.boxcfg.Tn_extrude
        flush_length_list = []
        self.box_action.cal_flush_list(flush_length, flush_length_list)
        for i in range(len(flush_length_list)):
            self.box_action.check_and_extrude(flush_length_list[i], speed, wait=True)
            self.box_action.blow()
            if self.box_action.box_save.error is not None:
                logging.warning('error: %s' % self.box_action.box_save.error)
                return False
            if i != len(flush_length_list) - 1:
                self.box_action.nozzle_clean(circle=False)
            else:
                self.box_action.nozzle_clean()
        self.box_action.move_to_safe_pos()
    def power_loss_same_material_process(self, last_tnn, tnn, vtnn):
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        self.box_action.communication_get_filament_sensor_state(Tnn_content['addr'], 'MATERIAL')
        material_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor', subpart='material')
        self.box_action.communication_get_filament_sensor_state(Tnn_content['addr'], 'CONNECTIONS')
        connections_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor',
                                                               subpart='connections')
        if material_status & connections_status & (1 << num_map[Tnn_content['num']]):
            if self.box_state.get_Tn_data(0, 0, uppart='filament_useup'):
                self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
                self.box_action.update_filament_pos(tnn, tnn)
                self.box_state.Tn_data['filament'] = 1
            self.box_action.communication_set_box_mode(Tnn_content['addr'], 'PRINT', num=Tnn_content['num'])
            ret = self.flush_material()
            if ret is False:
                self.box_state.clear_e_err()
                self.box_action.box_save.recode_err('e_err_tn_extrude_err', tnn=tnn, vtnn=vtnn)
                return False
            self.box_state.is_continue_print = False
            return True
        elif connections_status & (1 << num_map[Tnn_content['num']]):
            self.box_action.communication_set_box_mode(Tnn_content['addr'], 'PRINT', num=Tnn_content['num'])
        material_type = self.box_state.get_tn_save_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
        self.box_state.modify_Tn_data(Tnn_content['addr'], material_type, 'material_type', Tnn_content['num'])
        color_value = self.box_state.get_tn_save_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
        self.box_state.modify_Tn_data(Tnn_content['addr'], color_value, 'color_value', Tnn_content['num'])
        self.box_action.extrusion_all_materials()
        completion = self.reactor.register_callback(self.box_action.material_auto_refill)
        completion.wait()
        if self.box_action.get_filament_sensor_detect() is False:
            self.box_action.box_save.recode_err('filament_err', last_tnn, tnn, addr=Tnn_content['addr'],
                                                filament_sensor_enable=False)
        return True
    def Tn_action(self, vtnn):
        last_tnn = self.box_action.box_save.last_cmd
        tnn = self.box_state.Tnn_map[vtnn]
        self.box_action.get_box_mode_and_wait()
        if last_tnn:
            last_Tnn_content = self.box_state.get_Tnn_content(last_tnn)
            Tnn_content = self.box_state.get_Tnn_content(tnn)
            if last_Tnn_content == Tnn_content:
                if self.box_action.box_save.error is None or self.box_action.box_save.error == 'filament_err':
                    if self.box_state.is_continue_print:
                        logging.info('is_continue_print, last_tnn[%s] is the same with tnn[%s]' % (last_tnn, tnn))
                        if self.box_action.get_filament_sensor_detect():
                            ret = self.power_loss_same_material_process(last_tnn, tnn, vtnn)
                            if ret and self.box_action.box_save.last_cmd:
                                self.box_action.update_filament_pos(self.box_action.box_save.last_cmd,
                                                                    self.box_action.box_save.last_cmd)
                                self.box_state.Tn_data['filament'] = 1
                            return ret
                    elif self.box_action.get_filament_sensor_detect() is True:
                        temp = self.box_action.get_material_target_temp(tnn)
                        self.box_action.quickly_wait_heating(temp)
                        logging.info('last_tnn[%s] is the same with tnn[%s]' % (last_tnn, tnn))
                        return True
        if self.box_state.is_continue_print:
            self.box_state.is_continue_print = False
        self.box_action.box_save.save_printer_accel(self.box_action.gcode_move.speed * 60,
                                                    self.box_action.toolhead.get_max_accel(),
                                                    self.box_action.gcode_move.speed_factor)
        self.box_action.z_down()
        self.box_action.box_save.save_fan()
        if self.box_action.is_use_ending_material:
            ret = self.box_action.is_use_ending_material_flush(err='z_err_extrusion_all_materials_err', vtnn=vtnn)
            if ret is False:
                return False
        if self.box_action.box_save.last_cmd is not None or self.box_action.get_filament_sensor_detect():
            ret = self.box_action.cut_material()
            if ret is False:
                if self.box_state.extrude_err:
                    self.box_state.clear_e_err()
                    self.box_action.box_save.recode_err('e_err_cut_err', last_tnn, tnn)
                else:
                    self.box_action.box_save.recode_err('cut_err', tnn=tnn, vtnn=vtnn)
                return False
            self.box_action.go_to_extrude_pos()
            self.box_action.check_and_extrude(8, 300)
        else:
            self.box_action.go_to_extrude_pos()
        ret = self.box_action.box_retrude_material()
        if ret is False:
            self.box_action.box_save.recode_err('retrude_err', last_tnn, tnn)
            return False
        ret = self.box_action.box_extrude_material(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('box_extrude_err', last_tnn, tnn)
            return False
        ret = self.box_action.extruder_extrude(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
            return False
        if self.load_ai:
            self.load_ai.execute_toolhead_ai_waste_management()
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
            return False
        self.box_action.z_restore()
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.box_action.box_save.restore_printer_accel()
        if self.box_action.box_save.material_auto_refill_flag:
            self.box_action.box_save.material_auto_refill_flag = False
            self.gcode.run_script_from_command('RESUME')
        return True
    def retrude_err_retry_process(self):
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        tnn = self.box_action.box_save.error_tnn['tnn']
        if tnn is None:
            logging.warning('[error] last_tnn: %s, tnn: %s' % (last_tnn, tnn))
            return
        if last_tnn:
            last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
            ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
            if ret is False:
                return False
        elif self.box_action.box_save.error_tnn['addr']:
            ret = self.box_action.communication_set_box_mode(self.box_action.box_save.error_tnn['addr'], 'IDLE')
            if ret is False:
                return False
        self.box_action.box_save.clear_err()
        self.box_action.go_to_extrude_pos()
        ret = self.box_action.box_retrude_material()
        if ret is False:
            self.box_action.box_save.recode_err('retrude_err', last_tnn, tnn)
            return False
        ret = self.box_action.box_extrude_material(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('box_extrude_err', last_tnn, tnn)
            return False
        ret = self.box_action.extruder_extrude(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
            return False
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
            return False
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('M400')
        return True
    def box_extrude_err_retry_process(self):
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        tnn = self.box_action.box_save.error_tnn['tnn']
        if tnn is None:
            logging.warning('[error] tnn is None, last_tnn: %s, tnn: %s' % (last_tnn, tnn))
            return
        tnn_content = self.box_state.get_Tnn_content(tnn)
        ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        if ret is False:
            return False
        self.box_action.box_save.clear_err()
        ret = self.box_action.box_extrude_material(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('box_extrude_err', last_tnn, tnn)
            return False
        ret = self.box_action.extruder_extrude(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
            return False
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
            return False
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('M400')
        return True
    def extruder_extrude_err_retry_process(self):
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        tnn = self.box_action.box_save.error_tnn['tnn']
        if last_tnn is None and tnn is None:
            logging.warning('[error] last_tnn: %s, tnn: %s' % (last_tnn, tnn))
            return
        tnn_content = self.box_state.get_Tnn_content(tnn)
        ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        if ret is False:
            return False
        self.box_action.box_save.clear_err()
        ret = self.box_action.extruder_extrude(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
            return False
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
            return False
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('M400')
        return True
    def flush_err_retry_process(self):
        self.box_action.go_to_extrude_pos()
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        tnn = self.box_action.box_save.error_tnn['tnn']
        tnn_content = self.box_state.get_Tnn_content(tnn)
        self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
        self.box_action.box_save.clear_err()
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
            return False
        self.box_action.z_restore()
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.box_action.box_save.restore_printer_accel()
        return True
    def filament_err_retry_process(self, last_tnn=None, tnn=None):
        _last_tnn = self.box_action.box_save.error_tnn['last_tnn'] if last_tnn is None else last_tnn
        _tnn = self.box_action.box_save.error_tnn['tnn'] if tnn is None else tnn
        if _tnn is None:
            logging.warning('[error] tnn is None, last_tnn: %s, tnn: %s' % (_last_tnn, _tnn))
            return
        tnn_content = self.box_state.get_Tnn_content(_tnn)
        ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        if ret is False:
            return False
        self.box_action.box_save.clear_err()
        ret = self.box_action.box_extrude_material(_tnn)
        if ret is False:
            self.box_action.box_retrude_material()
            self.box_action.box_save.recode_err('box_extrude_err', _last_tnn, _tnn)
            return False
        ret = self.box_action.extruder_extrude(_tnn)
        if ret is False:
            self.box_action.box_save.recode_err('extruder_extrude_err', _last_tnn, _tnn)
            return False
        ret = self.material_change_flush(_last_tnn, _tnn)
        if ret is False:
            self.box_action.box_save.recode_err('flush_err', _last_tnn, _tnn)
            return False
        self.gcode.run_script_from_command('G92 E0')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('M400')
        return True
    def empty_print_retry_process(self):
        tnn = self.box_action.box_save.error_tnn['tnn']
        if tnn is None:
            logging.warning('[warning] tnn is None, error_tnn: %s' % tnn)
            self.box_action.box_save.clear_err()
            return
        tnn_content = self.box_state.get_Tnn_content(tnn)
        self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
        self.box_action.box_save.clear_err()
        temp = self.box_action.get_material_target_temp(tnn)
        self.box_action.quickly_wait_heating(temp)
    def macro_err_retry_process(self):
        gcmd = list(self.box_action.box_save.error_next_macro)
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        tnn = self.box_action.box_save.error_tnn['tnn']
        addr = self.box_action.box_save.error_tnn['addr']
        if tnn:
            tnn_content = self.box_state.get_Tnn_content(tnn)
            ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
            if ret is False:
                return False
        elif last_tnn:
            last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
            ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
            if ret is False:
                return False
        elif addr:
            ret = self.box_action.communication_set_box_mode(addr, 'IDLE')
            if ret is False:
                return False
        self.box_action.box_save.clear_err()
        logging.info('gcmd: %s' % gcmd)
        for i in range(len(gcmd)):
            self.gcode.run_script_from_command(gcmd[i])
        self.gcode.run_script_from_command('M400')
    def print_end_err_retry_process(self):
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        if last_tnn:
            last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
            ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
            if ret is False:
                return False
        self.box_action.box_save.clear_err()
        self.gcode.run_script_from_command('END_PRINT')
    def macro_extrusion_all_materials_err_retry_process(self):
        tnn = self.box_action.box_save.error_tnn['tnn']
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        self.box_action.box_save.clear_err()
        self.cmd_extrusion_all_materials(None)
        self.filament_err_retry_process(tnn=tnn, last_tnn=last_tnn)
    def print_end_move_to_cut_err_retry_process(self):
        self.box_action.box_save.clear_err()
        self.box_action.go_to_extrude_pos()
        ret = self.box_action.box_retrude_material()
        if ret is False:
            self.box_action.box_save.recode_err('print_end_err', self.box_action.box_save.last_cmd)
            return False
        self.box_action.move_to_safe_pos()
        self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
        self.box_action.box_save.last_cmd = None
    def Tnn_retry_process(self):
        logging.info('error: %s, tnn: %s, last_tnn: %s, addr: %s' % (
            self.box_action.box_save.error, self.box_action.box_save.error_tnn['tnn'],
            self.box_action.box_save.error_tnn['last_tnn'], self.box_action.box_save.error_tnn['addr']))
        self.box_action.box_save.last_err = None
        self.box_action.go_to_extrude_pos()
        if self.box_action.box_save.material_auto_refill_flag:
            self.box_action.box_save.material_auto_refill_flag = False
        if self.box_action.box_save.error == 'cut_err' or \
                self.box_action.box_save.error == 'z_err_extrusion_all_materials_err' or \
                self.box_action.box_save.error == 'e_err_tn_extrude_err':
            vtnn = self.box_action.box_save.error_tnn['vtnn']
            self.box_action.box_save.clear_err()
            self.Tn_action(vtnn)
        elif self.box_action.box_save.error == 'retrude_err' or self.box_action.box_save.error == 'e_err_cut_err':
            self.retrude_err_retry_process()
        elif self.box_action.box_save.error == 'box_extrude_err':
            self.box_extrude_err_retry_process()
        elif self.box_action.box_save.error == 'extruder_extrude_err':
            self.extruder_extrude_err_retry_process()
        elif self.box_action.box_save.error == 'flush_err':
            self.flush_err_retry_process()
        elif self.box_action.box_save.error == 'filament_err':
            self.filament_err_retry_process()
        elif self.box_action.box_save.error == 'empty_print':
            self.box_state.resume_flag = True
            logging.info('set resume_flag')
            self.empty_print_retry_process()
        elif self.box_action.box_save.error == 'macro_extrusion_all_materials_err':
            self.macro_extrusion_all_materials_err_retry_process()
        elif self.box_action.box_save.error == 'print_end_move_to_cut_err':
            self.print_end_move_to_cut_err_retry_process()
        elif self.box_action.box_save.error in self.box_action.box_save.macro_error_list:
            self.macro_err_retry_process()
        elif self.box_action.box_save.error in self.box_action.box_save.cr_break_err_list:
            self.cr_break_err_retry_process()
        elif self.box_action.box_save.error == 'print_end_err':
            self.print_end_err_retry_process()
        if self.box_action.box_save.error is not None:
            self.box_action.set_cool_temp()
        else:
            if self.box_action.print_stats.state == 'paused':
                self.gcode.run_script_from_command('RESUME')
                if self.box_state.resume_flag:
                    self.gcode.run_script_from_command('M400')
                    self.box_state.resume_flag = False
                    logging.info('clear resume_flag')
    def error_clear(self):
        error_tnn = self.box_action.box_save.error_tnn
        error = self.box_action.box_save.error
        logging.info('error: %s, error_tnn: %s' % (error, error_tnn))
        if error in self.box_action.box_save.cr_break_err_list:
            self.cr_break_err_clear()
            return
        if error not in self.box_action.box_save.error_list and error not in self.box_action.box_save.macro_error_list:
            logging.warning('[warning] error(%s) not in error list' % error)
            return
        if self.box_action.box_save.material_auto_refill_flag:
            self.box_action.box_save.material_auto_refill_flag = False
        if error in ('cut_err', 'macro_cut_err', 'flush_err', 'macro_flush_err', 'print_end_move_to_cut_err',
                     'z_err_extrusion_all_materials_err', 'e_err_tn_extrude_err'):
            pass
        elif error in ('retrude_err', 'macro_retrude_err', 'e_err_cut_err'):
            if error_tnn['last_tnn'] is None:
                if error_tnn['addr']:
                    ret = self.box_action.communication_set_box_mode(error_tnn['addr'], 'IDLE')
                    if ret is False:
                        return False
            else:
                last_tnn_content = self.box_state.get_Tnn_content(error_tnn['last_tnn'])
                ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
                if ret is False:
                    return False
        elif error in ('box_extrude_err', 'extruder_extrude_err', 'macro_box_extrude_err',
                       'macro_extruder_extrude_err'):
            if error_tnn['tnn'] is None:
                logging.warning('[warning] tnn is None, error_tnn: %s' % error_tnn)
                self.box_action.box_save.clear_err()
                return
            tnn_content = self.box_state.get_Tnn_content(error_tnn['tnn'])
            self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        elif error == 'state_err':
            if error_tnn['addr'] is None:
                logging.warning('[error] addr: %s' % error_tnn['addr'])
                self.box_action.box_save.clear_err()
                return
            self.box_action.communication_set_box_mode(error_tnn['addr'], 'IDLE')
        elif error == 'filament_err':
            self.box_action.box_save.box_filament_err = False
            if error_tnn['tnn'] is None:
                logging.warning('[warning] tnn is None, error_tnn: %s' % error_tnn)
                self.box_action.box_save.clear_err()
                return
            tnn_content = self.box_state.get_Tnn_content(error_tnn['tnn'])
            self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        elif error == 'empty_print':
            if error_tnn['tnn'] is None:
                logging.warning('[warning] tnn is None, error_tnn: %s' % error_tnn)
                self.box_action.box_save.clear_err()
                return
            tnn_content = self.box_state.get_Tnn_content(error_tnn['tnn'])
            self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
            self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
        elif error == 'print_end_err':
            if error_tnn['last_tnn'] is not None:
                last_tnn_content = self.box_state.get_Tnn_content(error_tnn['last_tnn'])
                ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
                if ret is False:
                    return False
            elif error_tnn['addr']:
                ret = self.box_action.communication_set_box_mode(error_tnn['addr'], 'IDLE')
                if ret is False:
                    return False
            elif self.box_action.box_save.last_cmd:
                tnn_content = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
                self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
        elif error == 'macro_extrusion_all_materials_err':
            tnn_content = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
            self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
            self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
            self.box_action.box_save.last_cmd = None
        self.box_action.box_save.clear_err()
    def box_start_get_connect(self, eventtime):
        num = 0
        for i in range(8):
            ret = self.box_action.communication_get_box_state((i & 3) + 1)
            if ret is True:
                if self.box_action.check_connect((i & 3) + 1) is False:
                    self.box_state.modify_Tn_data((i & 3) + 1, 'connect', 'state')
                    self.box_action.communication_set_box_mode((i & 3) + 1, 'IDLE')
            if self.box_state.get_Tn_data((i & 3) + 1, 'state') == 'connect':
                num += 1
            if num > 0:
                self.box_state.Tn_data['state'] = 'connect'
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
            else:
                self.box_state.Tn_data['state'] = 'disconnect'
    def get_connect_state(self):
        action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
        need_preload_addrs = 0
        for i in range(4):
            state = self.box_state.get_Tn_data(i + 1, 'state')
            if addr_manager_table_mb[i].online == 1 and addr_manager_table_mb[i].mode == 0 \
                    and (state == 'disconnect' or state == 'None'):
                self.box_state.modify_Tn_data(i + 1, 'connect', 'state')
                connected_type = addr_manager_table_mb[i].type
                if connected_type == DEV_TYPE_CFS_PRO:
                    self.box_state.modify_Tn_data(i + 1, 'CFS-Pro', 'type')
                elif connected_type == DEV_TYPE_MB:
                    self.box_state.modify_Tn_data(i + 1, 'CFS', 'type')
                self.box_action.communication_set_box_mode(i + 1, 'IDLE')
                self.box_action.communication_get_version_sn(i + 1)
                last_uuid = self.box_state.get_Tn_data(i + 1, 'uuid')
                new_uuid = addr_manager_table_mb[i].uniid
                logging.info(f'get_connect_state:  last_uuid:{last_uuid}, new_uuid:{new_uuid}')
                if state == 'None' or last_uuid != new_uuid:
                    need_preload_addrs |= 1 << i
                    self.box_action.communication_get_hardware_status(i + 1)
                    self.box_action.communication_get_filament_sensor_state(i + 1, 'MATERIAL')
                    material_status = self.box_state.get_Tn_inner_data(i + 1, 'filament_sensor', subpart='material')
                    Tn = 'T' + str(i + 1)
                    self.box_state.sync_tn_data(Tn, material_status)
                    self.reactor.register_callback(self.box_action.update_same_material_list)
                    self.box_state.modify_Tn_data(i + 1, addr_manager_table_mb[i].uniid, 'uuid')
                    self.load_dry_state()
                if self.box_action.box_save.preloading_en:
                    self.box_action.communication_set_pre_loading(i + 1, action_map['OPEN'])
                else:
                    self.box_action.communication_set_pre_loading(i + 1, action_map['CLOSE'])
        if need_preload_addrs != 0 and self.box_action.box_save.preloading_poweron \
                and self.box_action.get_filament_sensor_detect() is False:
            self.gcode.run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=%d' % need_preload_addrs)
    def cmd_first_power_on_preload(self, gcmd):
        action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
        addrs = gcmd.get_int('ADDRS', 0)
        for i in range(4):
            addr = i + 1
            if addrs & (1 << i):
                self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
                material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
                if material_status == 0:
                    continue
                logging.info('get_connect_state: get_filament_sensor_state material_status:%s' % material_status)
                self.box_action.communication_set_pre_loading(addr, action_map['RUN'], num=material_status)
                self.box_action.communication_get_rfid(addr, num=material_status)
                self.box_action.communication_get_remain_len(addr, num=material_status)
    def box_connect_state_check(self):
        num = 0
        for i in range(1, 5):
            state = self.box_action.box_state.get_Tn_data(i, 'state')
            if state == 'connect':
                num += 1
        if num == 0:
            self.box_action.box_state.modify_Tn_data(0, 'disconnect', None, uppart='state')
            if self.box_action.box_state.Tn_data['enable'] == 1:
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
        elif self.box_action.box_state.get_Tn_data(None, None, uppart='state') == 'disconnect':
            self.box_action.box_state.modify_Tn_data(0, 'connect', None, uppart='state')
            if self.box_action.box_state.Tn_data['enable'] == 1:
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
        elif self.box_action.box_state.get_Tn_data(None, None, uppart='state') == 'None':
            self.box_action.box_state.modify_Tn_data(0, 'connect', None, uppart='state')
            if self.box_action.box_state.Tn_data['enable'] == 1:
                self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
    def box_start_get_rfid_and_remain_len(self, eventtime):
        for i in range(1, 5):
            if self.box_state.get_Tn_data(i, 'state') == 'connect':
                self.box_action.communication_get_rfid(i, 15)
                self.box_action.communication_get_remain_len(i, 15)
    def box_end(self):
        if self.box_action.box_state.Tn_data['enable'] == 0:
            self.box_action.move_to_safe_pos()
            return
        if self.box_action.box_save.last_cmd is not None:
            if self.box_action.is_use_ending_material:
                ret = self.box_action.is_use_ending_material_flush(err='print_end_err',
                                                                   last_tnn=self.box_action.box_save.last_cmd)
                if ret is False:
                    return False
            if self.box_action.get_filament_sensor_detect():
                self.box_action.go_to_extrude_pos()
                temp = self.box_action.get_material_target_temp(tnn=self.box_action.box_save.last_cmd,
                                                                type=self.box_action.remain_material.type)
                self.box_action.quickly_wait_heating(temp)
                ret = self.box_action.move_to_cut()
                if ret is False:
                    self.box_state.clear_e_err()
                    self.box_action.box_save.recode_err('print_end_move_to_cut_err')
                    return False
            self.box_action.go_to_extrude_pos()
            ret = self.box_action.box_retrude_material()
            if ret is False:
                self.box_action.box_save.recode_err('print_end_err', self.box_action.box_save.last_cmd)
                return False
            self.box_action.move_to_safe_pos()
            self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
            self.box_action.box_save.last_cmd = None
        else:
            self.box_action.move_to_safe_pos()
    def error_resume_process(self):
        if self.box_action.box_state.Tn_data['enable'] == 0:
            logging.info('[error_resume_process] enable = 0')
            self.box_action.box_save.clear_resume_tnn()
            return
        if self.box_action.print_stats.state != 'paused':
            logging.info('[error_resume_process] state is not paused')
            self.box_action.box_save.clear_resume_tnn()
            return
        if self.box_action.box_save.resume_tnn is None:
            logging.info('[error_resume_process] resume_tnn is None')
            try:
                tnn = self.box_action.box_save.last_cmd
                if tnn:
                    tnn_content = self.box_action.box_state.get_Tnn_content(tnn)
                    if self.box_action.box_state.get_box_mode(tnn_content['addr']) == mode['IDLE']:
                        ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT',
                                                                         tnn_content['num'])
            except Exception as e:
                logging.warning(f'An exception:{e} occurred')
            return
        if self.box_action.get_filament_sensor_detect() is True and self.box_action.box_save.error == 'filament_err':
            logging.info('[error_resume_process] filament_err and filament_sensor detect')
            return
        tnn = self.box_action.box_save.resume_tnn
        self.box_action.box_save.clear_resume_tnn()
        self.box_action.box_save.clear_err()
        if self.box_action.get_filament_sensor_detect() is True:
            logging.info('[error_resume_process] filament sensor is detected')
            return
        self.box_action.go_to_extrude_pos()
        ret = self.box_action.box_retrude_material()
        if ret is False:
            self.box_action.box_save.recode_err('retrude_err', self.box_action.box_save.last_cmd, tnn)
        else:
            ret = self.box_action.box_extrude_material(tnn)
            if ret is False:
                self.box_action.box_save.recode_err('box_extrude_err', None, tnn)
            else:
                ret = self.box_action.extruder_extrude(tnn)
                if ret is False:
                    self.box_action.box_save.recode_err('extruder_extrude_err', None, tnn)
                else:
                    ret = self.material_change_flush(None, tnn)
                    if ret is False:
                        self.box_action.box_save.recode_err('flush_err', None, tnn)
                    else:
                        return True
        self.printer.lookup_object('pause_resume').resume_err = True
        self.box_action.move_to_safe_pos()
        self.gcode.run_script_from_command('M400')
    def cmd_modify_Tnn_map(self, gcmd):
        for Tnn in self.box_state.Tnn_map:
            tmp = gcmd.get_command_parameters().get(Tnn)
            if tmp is not None and tmp in self.box_state.Tnn_map:
                self.box_state.Tnn_map[Tnn] = tmp
        self.box_state.update_tn_save_data('tnn_map', tnn_map=self.box_state.Tnn_map, save=True)
        logging.info('Tnn_map: %s' % self.box_state.Tnn_map)
    def cmd_cut_state(self, gcmd):
        self.box_action.cut.state()
    def cmd_send_data(self, gcmd):
        logging.info('gcmd = %s' % gcmd)
        cmd = gcmd.get_int('CMD', 10, minval=0, maxval=32)
        data = gcmd.get_command_parameters().get('DATA')
        addr = gcmd.get_int('ADDR', None, minval=1, maxval=4)
        state = gcmd.get_int('STATE', None, minval=0, maxval=255)
        timeout = gcmd.get_int('TIMEOUT', 5, minval=1, maxval=120)
        data_encode = self.parse.parse_num_string_to_byte(data) if data is not None else ''
        if addr is None:
            logging.info('addr is None')
            addr = 0
        addr_encode = self.parse.parse_num_to_byte(addr)
        if state is None:
            self.gcode.respond_info('state is None')
            state = 0
        state_encode = self.parse.parse_num_to_byte(state)
        cmd_encode = self.parse.parse_num_to_byte(cmd)
        self.box_action.send_data(addr_encode, cmd_encode, timeout, state_encode, data_encode)
    def cmd_communication_test(self, gcmd):
        count = gcmd.get_int('COUNT', default=10, minval=0, maxval=1000000)
        timeout = gcmd.get_float('TIMEOUT', default=0.1, minval=0.0, maxval=1.0)
        interval = gcmd.get_float('INTERVAL', default=0.1, minval=0.01, maxval=1.0)
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_int('NUM', minval=0, maxval=255)
        self.box_action.communication_test(count, timeout, interval, addr, num)
    def cmd_modify_Tn_data(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_command_parameters().get('NUM')
        part = gcmd.get_command_parameters().get('PART')
        data = gcmd.get_command_parameters().get('DATA')
        self.box_state.modify_Tn_data(addr, data, part, num, cmd=True)
    def cmd_modify_Tn_inner_data(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_command_parameters().get('NUM')
        part = gcmd.get_command_parameters().get('PART')
        data = gcmd.get_command_parameters().get('DATA')
        # Stock passes no subpart, which modify_Tn_inner_data rejects: nothing is stored.
        self.box_state.modify_Tn_inner_data(addr, data, part, num)
    def cmd_create_connect(self, gcmd):
        if self.box_action.print_stats.state == 'printing':
            return
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_create_connect(addr)
    def cmd_extrude_process(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_command_parameters().get('NUM')
        if self.box_action.boxcfg.version == 0:
            trigger = gcmd.get_command_parameters().get('TRIGGER')
            self.box_action.communication_extrude_process(addr, num, trigger)
        elif self.box_action.boxcfg.version == 1:
            stage = gcmd.get_int('STAGE', default=2, minval=1, maxval=4)
            # Stock passes STAGE third, into communication_extrude_process's trigger.
            self.box_action.communication_extrude_process(addr, num, stage)
    def cmd_extrude2_process(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_command_parameters().get('NUM')
        trigger = gcmd.get_command_parameters().get('TRIGGER')
        self.box_action.communication_extrude2_process(addr, num, trigger)
    def cmd_get_version_sn(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_get_version_sn(addr)
    def cmd_get_hardware_status(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_get_hardware_status(addr)
    def cmd_retrude_process(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_command_parameters().get('NUM')
        trigger = gcmd.get_command_parameters().get('TRIGGER')
        self.box_action.communication_retrude_process(addr, num, trigger)
    def cmd_ctrl_connection_motor_action(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        action = gcmd.get_command_parameters().get('ACTION')
        self.box_action.communication_ctrl_connection_motor_action(addr, action)
    def cmd_get_filament_sensor_state(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        pos = gcmd.get_command_parameters().get('POSITION')
        self.box_action.communication_get_filament_sensor_state(addr, pos)
        self.gcode.respond_info('[box] filament sensor state: %x'
                                % self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart=pos.lower()))
    def cmd_set_box_mode(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        mode = gcmd.get_command_parameters().get('MODE')
        num = gcmd.get_command_parameters().get('NUM')
        if num is None:
            num = '0'
        self.box_action.communication_set_box_mode(addr, mode, num)
    def cmd_get_buffer_state(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_get_buffer_state(addr)
    def cmd_get_rfid(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_int('NUM', minval=0, maxval=15)
        self.box_action.communication_get_rfid(addr, num)
    def cmd_get_remain_len(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        num = gcmd.get_int('NUM', minval=0, maxval=15)
        self.box_action.communication_get_remain_len(addr, num)
    def cmd_get_box_state(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_get_box_state(addr)
    def cmd_get_box_mode(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        self.box_action.communication_get_box_mode(addr)
    def cmd_set_pre_loading(self, gcmd):
        addr = gcmd.get_int('ADDR', default=0, minval=1, maxval=4)
        action = gcmd.get_command_parameters().get('ACTION')
        num = gcmd.get_int('NUM', default=0, minval=0, maxval=15)
        power_on = gcmd.get_command_parameters().get('POWER_ON')
        if power_on == 'ENABLE':
            self.box_action.box_save.preloading_poweron = True
        elif power_on == 'DISABLE':
            self.box_action.box_save.preloading_poweron = False
        else:
            logging.warning("[warning] the param of 'POWER_ON' is error, only 'ENABLE' and 'DISABLE'")
        if action == 'CLOSE':
            self.box_action.box_save.preloading_en = False
            act = 0
        elif action == 'OPEN':
            self.box_action.box_save.preloading_en = True
            act = 1
        elif action == 'RUN':
            act = 2
        elif action == 'TIGHT':
            act = 3
        else:
            logging.warning("[warning] param error, ACTION only with 'OPEN' and 'CLOSE', 'RUN', 'TIGHT'")
            return
        if action == 'CLOSE' or action == 'OPEN':
            for i in range(1, 5):
                if self.box_action.check_connect(i):
                    self.box_action.communication_set_pre_loading(i, act, num)
        else:
            self.box_action.communication_set_pre_loading(addr, act, num)
    def cmd_measuring_wheel(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        action = gcmd.get_command_parameters().get('ACTION')
        if action == 'CLEAN':
            pass
        elif action == 'GET':
            pass
        else:
            logging.warning("param is error, ACTION only with 'GET' and 'CLEAN'")
            return
        self.box_action.communication_measuring_wheel(addr, action)
    def cmd_tighten_up_enable(self, gcmd):
        addr = gcmd.get_int('ADDR', minval=1, maxval=4)
        enable = gcmd.get_command_parameters().get('ENABLE')
        if enable == 'DISABLE':
            pass
        elif enable == 'ENABLE':
            pass
        else:
            logging.warning("param is error, ENABLE only with 'DISABLE' and 'ENABLE'")
            return
        self.box_action.communication_tighten_up_enable(addr, enable)
    def cmd_nozzle_clean(self, gcmd):
        circle = gcmd.get_int('CIRCLE', 1, minval=0, maxval=1)
        self.box_action.nozzle_clean(circle=(circle != 0))
    def cmd_move_to_safe_pos(self, gcmd):
        self.box_action.move_to_safe_pos()
    def cmd_Tn_Extrude(self, gcmd):
        # Stock passes Tn_extrude_percent fourth, into Tn_Extrude's max_temp.
        self.box_action.Tn_Extrude(self.box_action.boxcfg.Tn_extrude, self.box_action.boxcfg.Tn_extrude_velocity,
                                   self.box_action.boxcfg.Tn_extrude_temp, self.box_action.boxcfg.Tn_extrude_percent)
    def cmd_blow(self, gcmd):
        self.box_action.blow()
    def cmd_get_flush_len(self, gcmd):
        tmp = gcmd.get_command_parameters().get('SCV')
        if len(tmp) != 6:
            self.gcode.respond_info('warning, the length of "SCV" is not 6')
            return
        hex_pairs = [tmp[j:j + 2] for j in range(0, len(tmp), 2)]
        scv = [int(pair, 16) for pair in hex_pairs]
        self.gcode.respond_info('scv: %s' % scv)
        tmp = gcmd.get_command_parameters().get('TCV')
        if len(tmp) != 6:
            self.gcode.respond_info('warning, the length of "TCV" is not 6')
            return
        hex_pairs = [tmp[j:j + 2] for j in range(0, len(tmp), 2)]
        tcv = [int(pair, 16) for pair in hex_pairs]
        self.gcode.respond_info('tcv: %s' % tcv)
        self.box_action.get_flush_len(scv, tcv)
    def cmd_go_to_extrude_pos(self, gcmd):
        self.box_action.go_to_extrude_pos()
    def cmd_move_to_cut(self, gcmd):
        ret = self.box_action.move_to_cut()
        if ret is False:
            self.box_state.clear_e_err()
    def cmd_save_fan(self, gcmd):
        self.box_action.box_save.save_fan()
    def cmd_restore_fan(self, gcmd):
        self.box_action.box_save.restore_fan()
    def cmd_box_end(self, gcmd):
        self.box_end()
    def cmd_error_resume_process(self, gcmd):
        self.error_resume_process()
    def cmd_retrude_material_with_tnn(self, gcmd):
        self.box_action.go_to_extrude_pos()
        if self.box_action.get_filament_sensor_detect():
            self.box_action.Tn_Extrude(self.box_action.boxcfg.Tn_retrude, self.box_action.boxcfg.Tn_retrude_velocity,
                                       self.box_action.boxcfg.Tn_extrude_temp)
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 E-15 F120')
            self.gcode.run_script_from_command('G90')
        tnn = gcmd.get_command_parameters().get('TNN')
        if tnn is not None and tnn not in self.box_action.box_state.Tnn_map:
            logging.warning('TNN[%s] not in Tnn gcode' % tnn)
            return
        if tnn is None:
            self.gcode.respond_info('[box] retrude, no tnn')
            for i in range(1, 5):
                if self.box_action.check_connect(i):
                    self.box_action.communication_set_box_mode(i, 'IDLE')
                    self.box_action.communication_retrude_process(i, '0', 'MATERIAL')
            self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
            self.box_action.box_save.last_cmd = None
            return
        Tnn_content = self.box_state.get_Tnn_content(tnn)
        self.box_action.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
        self.box_action.communication_ctrl_connection_motor_action(Tnn_content['addr'], 'STOP')
        self.box_action.communication_retrude_process(Tnn_content['addr'], Tnn_content['num'], 'MATERIAL')
        self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
        self.box_action.box_save.last_cmd = None
    def cmd_generate_flush_array(self, gcmd):
        # Stock names this local str.
        str = gcmd.get_command_parameters().get('FLUSH_ARRAY')
        self.gcode.respond_info('str: %s' % str)
        rows = str.strip().split('_')
        flush_array = []
        for row in rows:
            elements = row.split(',')
            row_array = []
            for element in elements:
                if element:
                    row_array.append(int(element))
            if row_array:
                flush_array.append(row_array)
        self.gcode.respond_info('flush_array: %s' % flush_array)
        for i in range(4):
            for j in range(4):
                logging.info('flush_array[%d][%d] = %d' % (i, j, flush_array[i][j]))
    def cmd_show_Tnn_data(self, gcmd):
        color_map = {'F4E076': '浅黄', 'FF614B': '橙红', '6C84FF': '钴蓝', '9CFF4F': '草绿', 'BA552A': '褐色',
                     'FF1E1E': '大红', 'FFFFFF': '白色', '9EA7AE': '灰色', 'CE58F8': '紫色', '26EEEE': '天蓝',
                     '66DBA2': '浅绿', 'FF97E1': '嫩粉红', 'FF8B1F': '桔黄', '1B04AE': '深蓝', '000000': '黑色',
                     '7A92AC': '深灰', '00A3FF': '蓝色', '72A530': '橄榄绿', '3DDF57': '中绿', 'FF37AF': '粉色',
                     'FFF014': '柠檬黄', 'B2A1E1': '淡紫色', '8A43FF': '蓝紫', 'FFA800': '中黄'}
        data = copy.deepcopy(self.box_state.Tn_data)
        num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
        for addr in range(1, 5):
            for num in num_map:
                tn = 'T' + str(addr)
                cv = data[tn]['color_value'][num_map[num]]
                if cv != 'None' and cv[1:7] in color_map:
                    data[tn]['color_value'][num_map[num]] = color_map[cv[1:7]]
        self.gcode.respond_info('Tn_data: %s' % data)
    def cmd_set_enable_auto_refill(self, gcmd):
        self.box_state.Tn_data['auto_refill'] = gcmd.get_int('ENABLE', 1)
    def cmd_check_material_refill(self, gcmd):
        self.box_action.check_material_refill()
    def cmd_Tnn_retry_process(self, gcmd):
        self.Tnn_retry_process()
    def cmd_error_clear(self, gcmd):
        self.error_clear()
    def cmd_box_start_print(self, gcmd):
        action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
        for addr in range(1, 5):
            if self.box_action.check_connect(addr):
                if self.box_action.box_save.preloading_en:
                    self.box_action.communication_set_pre_loading(addr, action_map['CLOSE'], force=True)
                self.box_action.communication_tighten_up_enable(addr, 'DISABLE')
        if self.box_state.need_update_power_loss_info == False:
            self.box_state.need_update_power_loss_info = True
    def cmd_box_end_print(self, gcmd):
        action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
        for addr in range(1, 5):
            if self.box_action.check_connect(addr):
                if self.box_action.box_save.preloading_en:
                    self.box_action.communication_set_pre_loading(addr, action_map['OPEN'], force=True)
                self.box_action.communication_tighten_up_enable(addr, 'ENABLE')
        for Tnn in self.box_state.Tnn_map:
            self.box_state.Tnn_map[Tnn] = Tnn
        self.box_action.box_save.clear_resume_tnn()
        if self.box_state.need_update_power_loss_info == False:
            self.box_state.need_update_power_loss_info = True
        self.box_action.power_loss_clean()
        self.box_state.modify_Tn_data(0, 1, 0, uppart='enable')
        self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
        logging.info('Tnn_map: %s' % self.box_state.Tnn_map)
    def cmd_box_enable_CFS_print(self, gcmd):
        enable = gcmd.get_int('ENABLE', minval=0, maxval=1)
        if enable == 0:
            self.box_state.modify_Tn_data(0, 0, 0, uppart='enable')
            self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
            logging.info('disable box print')
            self.box_state.update_tn_save_data('enable', enable=0, save=True)
        else:
            self.box_state.modify_Tn_data(0, 1, 0, uppart='enable')
            self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
            logging.info('enable box print')
            self.box_state.update_tn_save_data('enable', enable=1, save=True)
    def cmd_extrusion_all_materials(self, gcmd):
        ret = self.box_action.extrusion_all_materials()
        if ret is False:
            self.box_action.box_save.clear_err()
            self.box_state.clear_e_err()
            self.box_action.box_save.recode_err('macro_extrusion_all_materials_err')
            return
        self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
        self.box_action.box_save.last_cmd = None
        self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
    def cmd_power_loss_restore(self, gcmd):
        self.box_action.power_loss_restore()
    def cmd_update_same_material_list(self, gcmd):
        self.box_state.update_same_material_list()
    def cmd_BOX_SET_CURRENT_BOX_IDLE_MODE(self, gcmd):
        if self.box_action.box_save.last_cmd is not None:
            Tnn_connent = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
            self.box_action.communication_set_box_mode(Tnn_connent['addr'], 'IDLE')
    def dump_dry_state(self):
        with open(self.box_action.dry_record_file, 'w') as f:
            material_bin_status = {key: value.get('material_bin_status')
                                   for key, value in self.box_state.Tn_data.items() if key in ('T1', 'T2', 'T3', 'T4')}
            dry_run_info = {info.num: info.to_dict() for info in self.box_action.dry_running_info}
            material_bin_status.update(dry_run_info)
            json.dump(material_bin_status, f)
    def load_dry_state(self):
        try:
            with open(self.box_action.dry_record_file, 'r') as f:
                record_data = json.load(f)
        except FileNotFoundError:
            logging.warning(f'Dry state file not found, skipping: {self.box_action.dry_record_file}')
            return
        except json.JSONDecodeError as e:
            logging.error(f'Failed to parse dry state JSON: {e}')
            return
        except Exception as e:
            logging.error(f'Unexpected error loading dry state: {e}')
            return
        sync_keys = ('auto_dry_enable', 'auto_humidity_enable')
        for key, value in record_data.items():
            if key in ('T1', 'T2', 'T3', 'T4'):
                tgt_bins = self.box_state.Tn_data.get(key, {}).get('material_bin_status', [])
                for tgt, src in zip(tgt_bins, value):
                    tgt.update({k: src.get(k, 0) for k in sync_keys})
            elif key in ('1', '2', '3', '4'):
                box_idx = int(key) - 1
                self.box_action.dry_running_info[box_idx] = DryRunInfo(**value)
    def heart_process(self, eventtime):
        def get_dry_status():
            if self.box_action.communication_get_dry_mode(communication_addr, b'\x01'):
                self.box_action.communication_get_dry_mode(communication_addr, b'\x02')
        num = 0
        max_time = 5
        timeout_times = [5, 5, 5, 5]
        remain_len_counter = 0
        dry_status_counter = 0
        for i in range(10):
            if self.box_action.box_save.preloading_poweron is None:
                self.reactor.pause(self.reactor.monotonic() + 0.5)
            else:
                logging.info('get preloading_poweron, %s' % self.box_action.box_save.preloading_poweron)
                break
        from collections import deque
        loop_addr_queue = deque([1, 2, 3, 4])
        while True:
            printer_state = self.box_action.print_stats.state
            if printer_state in ('printing', 'paused'):
                if self.box_action.box_save.last_cmd:
                    printing_addr = int(self.box_action.box_save.last_cmd[1])
                    if printing_addr in loop_addr_queue:
                        loop_addr_queue.remove(printing_addr)
                    loop_addr_queue.appendleft(printing_addr)
            for num in loop_addr_queue:
                if self.printer.is_shutdown():
                    return
                self.get_connect_state()
                communication_addr = num + BoxProtol.START_ADDR - 1
                if self.box_action.check_connect(num) and self.box_action.heart_process_enable[num - 1]:
                    ret = self.box_action.communication_get_box_state(communication_addr)
                    if ret is None:
                        timeout_times[num - 1] -= 1
                        logging.info('communication_get_box_state return false, timeout_times: %d' % timeout_times[num - 1])
                    else:
                        timeout_times[num - 1] = max_time
                        box_type = self.box_action.box_state.get_Tn_data(communication_addr, 'type')
                        if box_type == 'CFS-Pro':
                            dry_status_counter += 1
                            if dry_status_counter >= 4:
                                dry_status_counter = 0
                                get_dry_status()
                        remain_len_counter += 1
                        if remain_len_counter >= 10 and self.box_action.heart_process_enable[num - 1]:
                            remain_len_counter = 0
                            self.box_action.communication_get_remain_len(num, 15)
                        if box_type == 'CFS-Pro' and self.box_action.heart_process_enable[num - 1]:
                            printer_state = self.box_action.print_stats.state
                            if printer_state != 'printing' and printer_state != 'paused':
                                gcode_mutex = self.gcode.get_mutex()
                                if gcode_mutex.test():
                                    self.reactor.pause(self.reactor.monotonic() + 0.05)
                                    logging.info('gcode mutex locked')
                                else:
                                    with gcode_mutex:
                                        logging.info('no lock ready to check auto dry')
                                        self.box_action.communication_auto_dry(num)
                                        logging.info('no lock finish to check auto dry')
                            else:
                                logging.info('printing ready to check auto dry')
                                self.box_action.communication_auto_dry(num)
                                logging.info('printing finish to check auto dry')
                    if timeout_times[num - 1] <= 0:
                        self.box_action.timeout_process(num)
                self.box_connect_state_check()
                self.test_error()
                self.reactor.pause(self.reactor.monotonic() + 1.0)
    def cmd_disable_heart_process(self, gcmd):
        tnn = gcmd.get('TNN')
        self.box_action.disable_heart_process(tnn)
    def cmd_enable_heart_process(self, gcmd):
        tnn = gcmd.get('TNN')
        self.box_action.enable_heart_process(tnn)
    def cmd_get_gcode_used_tnn(self, gcmd):
        self.box_action.get_gcode_used_tnn()
    def test_error(self):
        if self.box_action.box_save.error:
            return
        if self.test == 'empty_print':
            if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
                self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
            if self.box_state.resume_flag:
                logging.warning('wait resume end')
                return False
            self.box_action.box_save.recode_err('empty_print', tnn=self.box_action.box_save.last_cmd)
            error(key_enwind_err, self.gcode, self.reactor, self.box_action.print_stats.state, self.box_action.box_save)
    def cmd_make_error(self, gcmd):
        error_list = ['empty_print', 'flush_err', 'extrude_timeout']
        error_index = gcmd.get_int('ERROR_INDEX', default=255)
        if error_index == 255 or error_index >= len(error_list):
            self.gcode.respond_info('param of "ERROR_INDEX" is error\n\t error_list: %s' % error_list)
            self.test = None
            return
        tnn = None
        for index, value in enumerate(error_list):
            if error_index == index:
                self.gcode.respond_info('make %s error' % value)
                if value == 'empty_print':
                    if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
                        self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
                    self.box_action.box_save.recode_err('empty_print', tnn=self.box_action.box_save.last_cmd)
                    error(key_enwind_err, self.gcode, self.reactor, self.box_action.print_stats.state,
                          self.box_action.box_save)
                    self.test = value
                    return
                elif value == 'flush_err':
                    if self.box_action.box_save.last_cmd is None:
                        self.gcode.respond_info('[error] need to extrude before this')
                    self.box_action.box_save.recode_err('flush_err', tnn, self.box_action.box_save.last_cmd)
                    return
                elif value == 'extrude_timeout':
                    if self.box_action.test:
                        self.box_action.test = False
                    else:
                        self.box_action.test = True
                    self.gcode.respond_info('extrude_timeout, test: %s' % self.box_action.test)
    def cmd_show_error(self, gcmd):
        self.gcode.respond_info('error: %s, error_tnn: %s' % (self.box_action.box_save.error,
                                                              self.box_action.box_save.error_tnn))
    def cmd_show_flush_list(self, gcmd):
        flush_length = gcmd.get_float('FLUSH_LENGTH', default=0)
        flush_length_list = []
        self.box_action.cal_flush_list(flush_length, flush_length_list)
        self.gcode.respond_info('flush_length: %s' % flush_length_list)
    def cr_break_err_clear(self):
        vtnn = self.box_action.box_save.error_tnn['vtnn']
        last_tnn = self.box_action.box_save.error_tnn['last_tnn']
        self.box_action.box_save.clear_err()
        tnn_content = None
        if vtnn:
            tnn = self.box_state.Tnn_map[vtnn]
            tnn_content = self.box_state.get_Tnn_content(tnn)
        elif last_tnn:
            tnn_content = self.box_state.get_Tnn_content(last_tnn)
        else:
            logging.info('unmarked')
            return
        self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
    def cr_break_err_retry_process(self):
        if self.box_action.box_save.error == 'cr_break_ending_flush_err':
            self.box_action.box_save.clear_err()
            self.gcode.run_script_from_command('CR_BOX_PRE_OPT')
        elif self.box_action.box_save.error == 'cr_break_cut_err':
            self.box_action.box_save.clear_err()
            self.gcode.run_script_from_command('CR_BOX_CUT')
        elif self.box_action.box_save.error == 'cr_break_retrude_err':
            self.box_action.box_save.clear_err()
            self.gcode.run_script_from_command('CR_BOX_RETRUDE')
        elif self.box_action.box_save.error == 'cr_break_box_extrude_err':
            vtnn = self.box_action.box_save.error_tnn['vtnn']
            self.box_action.box_save.clear_err()
            self.gcode.run_script_from_command('CR_BOX_EXTRUDE TNN=%s' % vtnn)
        elif self.box_action.box_save.error == 'cr_break_extruder_extrude_err':
            vtnn = self.box_action.box_save.error_tnn['vtnn']
            self.box_action.box_save.clear_err()
            tnn = self.box_state.Tnn_map[vtnn]
            ret = self.box_action.extruder_extrude(tnn)
            if ret is False:
                self.box_action.box_save.recode_err('cr_break_extruder_extrude_err', vtnn=vtnn)
                return False
        elif self.box_action.box_save.error == 'cr_break_flush_err':
            vtnn = self.box_action.box_save.error_tnn['vtnn']
            self.box_action.box_save.clear_err()
            self.gcode.run_script_from_command('CR_BOX_FLUSH TNN=%s' % vtnn)
    def cmd_CR_BOX_PRE_OPT_EXTRA(self, gcmd):
        self.box_action.z_down()
        self.gcode.run_script_from_command('G90')
        # Stock reads boxcfg on the wrapper, which has none: AttributeError.
        self.gcode.run_script_from_command('G0 Y%.2f' % self.boxcfg.pre_cut_pos_y)
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_PRE_OPT(self, gcmd):
        if self.box_action.box_state.Tn_data['enable'] == 0:
            return
        if self.box_state.Tn_data['state'] != 'connect':
            return
        self.box_action.Tn_action_flag = True
        if self.box_action.print_stats.state == 'printing':
            self.box_state.need_update_power_loss_info = False
        self.box_action.set_flushing_sign()
        if self.box_action.is_use_ending_material:
            ret = self.box_action.is_use_ending_material_flush(err='cr_break_ending_flush_err')
            if ret is False:
                return False
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_CUT(self, gcmd):
        if self.box_action.box_save.last_cmd is not None or self.box_action.get_filament_sensor_detect():
            ret = self.box_action.break_move_to_cut()
            if ret is False:
                if self.box_state.extrude_err:
                    self.box_state.clear_e_err()
                    self.box_action.box_save.recode_err('cr_break_cut_err')
                else:
                    self.box_action.box_save.recode_err('cr_break_cut_err')
                return False
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_RETRUDE(self, gcmd):
        length = gcmd.get_float('LENGTH', default=0)
        if length:
            if self.box_action.box_save.last_cmd:
                self.box_action.break_box_extruder_retrude(length)
            else:
                logging.info('hys: length = %s, last_cmd: %s' % (length, self.box_action.box_save.last_cmd))
            return
        ret = self.box_action.box_retrude_material()
        if ret is False:
            self.box_action.box_save.recode_err('cr_break_retrude_err', self.box_action.box_save.last_cmd)
            return False
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_EXTRUDE(self, gcmd):
        vtnn = gcmd.get('TNN')
        tnn = self.box_state.Tnn_map[vtnn]
        if self.box_action.get_filament_sensor_detect():
            logging.info('hys: filament_sensor detected, return')
            return
        ret = self.box_action.box_extrude_material(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('cr_break_box_extrude_err', tnn=tnn, vtnn=vtnn)
            return False
        ret = self.box_action.extruder_extrude(tnn)
        if ret is False:
            self.box_action.box_save.recode_err('cr_break_extruder_extrude_err', tnn=tnn, vtnn=vtnn)
            return False
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_WASTE(self, gcmd):
        if self.load_ai is None:
            logging.warning('load_ai module not found, skip waste detection')
            return
        logging.info('execute_toolhead_ai_waste_management start: ai_switch=%d, ai_waste_switch=%d, t_command_count=%d'
                     % (self.load_ai.ai_switch, self.load_ai.ai_waste_switch, self.load_ai.t_command_count))
        self.gcode.respond_info('ai_switch = %d, ai_waste_switch = %d \n'
                                % (self.load_ai.ai_switch, self.load_ai.ai_waste_switch))
        if self.load_ai.t_command_count < 2:
            self.load_ai.t_command_count += 1
            return
        self.load_ai.t_command_count = 0
        if int(self.load_ai.ai_waste_switch) != 1:
            logging.info('ai_waste_switch is disabled, skip waste detection')
            return
        self.gcode.run_script_from_command('LOAD_AI_NOZZLE_CAM_POWER_ON')
        self.gcode.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G1 X-2 F12000')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('G1 X9 F12000')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('G4 P2000')
        self.gcode.run_script_from_command('M400')
        self.gcode.respond_info('WILL LOAD_AI_DEAL')
        self.gcode.run_script_from_command('LOAD_AI_DETECT_WASTE')
        self.gcode.run_script_from_command('LOAD_AI_NOZZLE_CAM_POWER_OFF')
        self.gcode.run_script_from_command('G1 X-7')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('G90')
        logging.info('execute_toolhead_ai_waste_management end!!!')
    def cmd_CR_BOX_FLUSH(self, gcmd):
        vtnn = gcmd.get('TNN')
        tnn = self.box_state.Tnn_map[vtnn]
        last_tnn = self.box_action.box_save.last_cmd_tmp
        ret = self.material_change_flush(last_tnn, tnn)
        if ret is False:
            self.box_action.box_save.recode_err('cr_break_flush_err', tnn=tnn, vtnn=vtnn)
            return False
        self.gcode.run_script_from_command('M400')
    def cmd_CR_BOX_END_OPT(self, gcmd):
        self.box_action.Tn_action_flag = False
        if self.box_action.print_stats.state == 'printing':
            self.box_state.need_update_power_loss_info = True
        self.box_action.reset_flushing_sign()
    def cmd_CR_BOX_END_OPT_EXTRA(self, gcmd):
        self.box_action.z_restore()
        self.box_action.move_to_safe_pos()
        self.gcode.run_script_from_command('M400')
    def cmd_BOX_SET_DRY_MODE(self, gcmd):
        addr = gcmd.get_int('ADDR')
        dry_mode = gcmd.get_int('MODE', 0)
        num = gcmd.get_int('NUM', 1)
        if num != 1 and num != 2:
            logging.warning(f'invalid bin num: {num}, addr: {addr}')
            return
        self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
        material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
        if dry_mode == 1:
            for i in range((num - 1) * 2, num * 2):
                if (1 << i) & material_status:
                    logging.warning(f'box {addr} bin {num} has material not retracted, cannot start dry mode')
                    return
        if self.box_action.dry_status and (self.box_action.dry_status.fault_left or
                                           self.box_action.dry_status.fault_right):
            logging.warning(f'box {addr} has dry fault, cannot start dry mode')
            return
        tn_data_position = f'T{addr - BoxProtol.START_ADDR + 1}'
        temperature = gcmd.get_int('TARGET_TEMP', 38)
        dry_time = gcmd.get_int('TOTAL_TIME')
        material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][num - 1]
        if dry_mode == 1:
            material_bin['total_time'] = dry_time
            material_bin['left_time'] = dry_time
            material_bin['progress'] = 0
            material_bin['reason'] = 0
        self.box_action.box_state.Tn_data[tn_data_position]['material_bin_status'][num - 1] = material_bin
        if dry_mode != 3:
            self.box_action.communication_set_dry_mode(addr, bytes([0]), num.to_bytes(1, 'big'), temperature, 0,
                                                       dry_time)
        self.box_action.communication_set_dry_mode(addr, dry_mode.to_bytes(1, 'big'), num.to_bytes(1, 'big'),
                                                   temperature, 0, dry_time)
        box_index = addr - BoxProtol.START_ADDR
        self.box_action.dry_running_info[box_index].is_running = True
        self.box_action.dry_running_info[box_index].running_mode[num - 1] = 1
        if dry_mode == 0:
            material_bin['reason'] = 1
            if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
                return
            if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
                return
        elif dry_mode == 1:
            if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
                return
            if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
                return
    def cmd_BOX_GET_DRY_MODE(self, gcmd):
        addr = gcmd.get_int('ADDR')
        num = gcmd.get_int('NUM', 1)
        self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big'))
    def cmd_BOX_SET_AUTO_DRY_MODE(self, gcmd):
        addr = gcmd.get_int('ADDR')
        is_auto = gcmd.get_int('ENABLE', 0)
        dry_and_humidity = gcmd.get_int('TARGET_DRY_AND_HUMIDITY', default=35)
        target_temp = gcmd.get_int('TARGET_TEMP', default=None)
        keep_dry_time = gcmd.get_int('TOTAL_TIME', default=30)
        keep_dry_bin_choice = gcmd.get_int('KEEP_DRY_BIN_CHOICE', default=1)
        if BoxProtol.START_ADDR <= addr < BoxProtol.START_ADDR + 4:
            box_index = addr - BoxProtol.START_ADDR
        else:
            box_index = addr - 1
        dry_run_info = self.box_action.dry_running_info[box_index]
        if keep_dry_bin_choice == 1:
            dry_run_info.dry_auto_left = is_auto
            if is_auto == 1:
                dry_run_info.dry_auto_right = 0
        elif keep_dry_bin_choice == 2:
            dry_run_info.dry_auto_right = is_auto
            if is_auto == 1:
                dry_run_info.dry_auto_left = 0
        else:
            dry_run_info.dry_auto_left = is_auto
            dry_run_info.dry_auto_right = is_auto
        dry_run_info.keep_temp = target_temp
        dry_run_info.keep_dry_and_humidity = dry_and_humidity
        dry_run_info.keep_dry_time = keep_dry_time
        tn_data_position = f'T{addr - BoxProtol.START_ADDR + 1}'
        left_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][0]
        right_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][1]
        left_material_bin['auto_dry_enable'] = dry_run_info.dry_auto_left
        right_material_bin['auto_dry_enable'] = dry_run_info.dry_auto_right
        self.box_state.Tn_data[tn_data_position]['material_bin_status'][0] = left_material_bin
        self.box_state.Tn_data[tn_data_position]['material_bin_status'][1] = right_material_bin
        self.dump_dry_state()
    def cmd_BOX_PAUSE_DRY(self, gcmd):
        addr = gcmd.get_int('ADDR')
        num = gcmd.get_int('NUM', 1)
        logging.warning(f'BOX_PAUSE_DRY command received for addr: {addr}, num: {num}')
    def cmd_CONTINUE_PAUSE_DRY(self, gcmd):
        addr = gcmd.get_int('ADDR')
        num = gcmd.get_int('NUM', 1)
        logging.warning(f'CONTINUE_PAUSE_DRY command received for addr: {addr}, num: {num}')
    def cmd_BOX_SET_AUTO_HUMIDITY_MODE(self, gcmd):
        addr = gcmd.get_int('ADDR')
        is_auto = gcmd.get_int('ENABLE', 0)
        if BoxProtol.START_ADDR <= addr < BoxProtol.START_ADDR + 4:
            box_index = addr - BoxProtol.START_ADDR
        else:
            box_index = addr - 1
        dry_run_info = self.box_action.dry_running_info[box_index]
        keep_dry_bin_choice = gcmd.get_int('KEEP_DRY_BIN_CHOICE', default=2)
        if keep_dry_bin_choice == 1:
            dry_run_info.humidity_auto_left = is_auto
            # Stock clears dry_auto_right here, not humidity_auto_right.
            dry_run_info.dry_auto_right = 0
        elif keep_dry_bin_choice == 2:
            dry_run_info.humidity_auto_left = 0
            dry_run_info.humidity_auto_right = is_auto
        else:
            dry_run_info.humidity_auto_left = is_auto
            dry_run_info.humidity_auto_right = is_auto
        tn_data_position = f'T{addr - BoxProtol.START_ADDR + 1}'
        left_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][0]
        right_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][1]
        if keep_dry_bin_choice & 1:
            left_material_bin['auto_humidity_enable'] = is_auto
        if keep_dry_bin_choice & 2:
            right_material_bin['auto_humidity_enable'] = is_auto
        self.box_state.Tn_data[tn_data_position]['material_bin_status'][0] = left_material_bin
        self.box_state.Tn_data[tn_data_position]['material_bin_status'][1] = right_material_bin
        self.dump_dry_state()
