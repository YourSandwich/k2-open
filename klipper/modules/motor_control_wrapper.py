# Closed-loop motor control for the K2 Plus: the x, y, z, z1 and extruder motor boards
#
# Mirrors stock extras/motor_control_wrapper.cpython-39.so of firmware 1.1.8.0
# (the same file in 1.1.7.0 and 1.1.8.2), its bugs included
# (notes/motor_control_wrapper.decode.md, notes/issues/motor_control_wrapper.md).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import struct
import logging
import time
import math
import types
import mcu
import math
from typing import Tuple
from numbers import Number
from collections import defaultdict

from extras.box_wrapper import ParseData, TIMEOUT_MAX, TIMEOUT_LONG_TIME

Motor_cmd = {
    'reboot': b'\x01',
    'encoder_calibrate_official': b'\x03',
    'elec_offset_calibrate': b'\x04',
    'boot': b'\x0b',
    'read485_addr': b'\x0e',
    'set485_addr': b'\x0e',
    'control': b'\x05',
    'protection': b'\x0c',
    'get': b'\x08',
    'flash_param': b'\x07',
    'sys_param': b'\x06',
    'systemid': b'\x0d',
    'version': b'\x0f',
    'stall_mode': b'\x11',
    'dev_uuid': b'\x12',
    'err_detail_data': b'\x13',
    'cut_detail_data': b'\x14',
    'pos_data_sample': b'\x15',
    'spd_data_sample': b'\x16',
}

Motor_Addr = {
    '0': b'\x80',
    '1': b'\x81',
    '2': b'\x82',
    '3': b'\x83',
    '4': b'\x84',
    '5': b'\x85',
    '6': b'\x86',
    '7': b'\x87',
    '8': b'\x88',
    '9': b'\xff',
}

ERR_CODE_TO_UNION = {
    1: ('<ii', ('upper_encoder_pulse', 'lower_encoder_pulse')),
    4: ('<f', ('peak_overcurrent_A',)),
    8: ('<ff', ('continuous_overcurrent_A', 'time_s')),
    32: ('<ff', ('speed_over_limit_rad_s', 'time_s')),
    64: ('<ff', ('pos_over_limit_max_rad', 'pos_over_limit_min_rad')),
    128: ('<f', ('pos_cmd_mutation_turns',)),
    256: ('<ff', ('pos_tracking_error_max_rad', 'time_s')),
    0: ('<f', ('peak_overcurrent_A',)),
}

NO_ERR_CODE_TO_GET = {'pos_fdb': 5, 'spd_fdb': 6, 'id_fdb': 7, 'iq_fdb': 8}

motor_error_dict = {
    '0': ['key781', 'ERR_NUM_ENCODER_MUTATION', '编码器跳变'],
    '1': ['key782', 'ERR_NUM_ENCODER_READ_ERR', '编码器读取错误'],
    '2': ['key783', 'ERR_NUM_SOFTWARE_PEAK_CURRENTOVER_LIMIT', '软件触发峰值过流'],
    '3': ['key784', 'ERR_NUM_SOFTWARE_CONTINUE_CURRENT_OVER_LIMIT', '软件触发持续过流'],
    '4': ['key785', 'ERR_NUM_HARDWARE_CURRENT_OVER_LIMIT', '硬件触发过流'],
    '5': ['key786', 'ERR_NUM_SPEED_FDB_CONTINUE_OVER_LIMIT', '速度持续超限'],
    '6': ['key787', 'ERR_NUM_POS_FDB_OVER_LIMIT', '位置超限'],
    '7': ['key788', 'ERR_NUM_POS_CMD_MUTATION', '位置指令跳变'],
    '8': ['key789', 'ERR_NUM_EXCESSIVE_POS_TRACKING_ERROR', '位置跟踪误差过大'],
    '9': ['key790', 'ERR_NUM_MOTOR_CHECK_ValueAbnormal', '电阻电感值异常'],
    '10': ['key791', 'ERR_NUM_MOTOR_CHECK_UnStable', '阶跃响应还没稳定'],
    '11': ['key792', 'ERR_NUM_MOTOR_CHECK_MotorPhaseNotConnected', '电机没有连接'],
    '12': ['key793', 'ERR_NUM_MOTOR_CHECK_MotorPhaseResistanceDifferent', '两相电阻偏差过大(电机线圈短路)'],
    '13': ['key794', 'ERR_NUM_MOTOR_CHECK_OtherErr', '电阻检查中的其他错误'],
}

motor_warning_dict = {
    '0': ['key795', 'ERR_NUM_COMMUNICATION_ERR', '通讯错误'],
    '1': ['key796', 'ERR_NUM_MOTOR_POWER_SUPPLY_TOO_LOW', '电源电压过低'],
    '2': ['key797', 'ERR_NUM_MCU_OVER_HEATING', 'MCU温度过高'],
}

TIMEOUT_SHORT_TIME_MS = 50
TIMEOUT_LONG_TIME_MS = 2000
TIMEOUT_LONGER_TIME_MS = 60000

MOTOR_NUM = [1, 2, 3, 4]
MOTOR_NUM_TO_NAME = {1: 'x', 2: 'y', 3: 'z', 4: 'z1', 5: 'e'}
MOTOR_NUM_TO_IO_ADDR = {1: '1', 2: '2', 3: '3', 4: '4', 5: '5'}
MOTOR_NAME_TO_NUM = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 5}

key_cut_filament_err = '!! {"code":"key854", "msg":"the presence of filament when cutting detected", "values": []}'
key_cut_pos_err = '!! {"code":"key855", "msg":"cut position error", "values": [%.2f, %.2f, %.2f]}'
key_cutter_not_exist = '!! {"code":"key866", "msg":"no cutter", "values": []}'

class Motor_Control(object):
    def __init__(self, config):
        self.config = config
        self.printer = config.get_printer()
        self.reactor = self.printer.get_reactor()
        self.motor_closed_loop = config.getlist('motor_closed_loop', [])
        self.motor_params_table = {}
        self.switch = config.getint('switch')
        self.is_ready = True
        if self.switch == 1:
            self.motor_pin_init()
            self.motor_init(config)
            self.is_ready = False
        self.overcurrent_switch = config.getint('overcurrent_switch', 0)
        self.retries = config.getint('retries', 4)
        self.cut_pos_offset = config.getfloat('cut_pos_offset', 0.4)
        self.gcode = self.printer.lookup_object('gcode')
        self.box_action = self.printer.lookup_object('box').box_action
        self.parse = ParseData()
        self.motor_warning_code = {'1': [], '2': [], '3': [], '4': [], '5': []}
        self.motor_error_code = {'1': [], '2': [], '3': [], '4': [], '5': []}
        self.is_homing = False
        self.cut_state = False
        self.is_check_cut_pos_start = False
        self.auto_retry = True
        self.wait_auto_retry_end = False
        self.dev_uuid = {k: [] for k in MOTOR_NAME_TO_NUM}
        self.mcu = mcu.get_printer_mcu(self.printer, 'mcu')
        self.nozzle_mcu = mcu.get_printer_mcu(self.printer, 'nozzle_mcu')
        self.oid = self.nozzle_mcu.create_oid()
        self.nozzle_mcu.register_config_callback(self._build_config)
        self._stats_motor_get_value = ''
        self.motor_params_init = False
        self._param_modifi_data = defaultdict(list)
        self.gcode.register_command('MOTOR_REBOOT', self.motor_reboot, desc=self.motor_reboot_help)
        self.gcode.register_command('MOTOR_ENCODER_CALIBRATE_OFFICIAL', self.motor_encoder_calibrate_official,
                                    desc=self.motor_encoder_calibrate_official_help)
        self.gcode.register_command('MOTOR_ELEC_OFFSET_CALIBRATE', self.motor_elec_offset_calibrate,
                                    desc=self.motor_elec_offset_calibrate_help)
        self.gcode.register_command('MOTOR_BOOT', self.motor_boot, desc=self.motor_boot_help)
        self.gcode.register_command('MOTOR_READ_ADDR', self.motor_read485_addr, desc=self.motor_read485_addr_help)
        self.gcode.register_command('MOTOR_SET_ADDR', self.motor_set485_addr, desc=self.motor_set485_addr_help)
        self.gcode.register_command('MOTOR_CONTROL', self.motor_control, desc=self.motor_control_help)
        self.gcode.register_command('MOTOR_GET', self.motor_get, desc=self.motor_get_help)
        self.gcode.register_command('MOTOR_FLASH_PARAM', self.motor_flash_param, desc=self.motor_flash_param_help)
        self.gcode.register_command('MOTOR_SYS_PARAM', self.motor_sys_param, desc=self.motor_sys_param_help)
        self.gcode.register_command('MOTOR_VERSION', self.motor_version, desc=self.motor_version_help)
        self.gcode.register_command('MOTOR_AUTO_CHECK_PROTECTION', self.motor_auto_check_protection,
                                    desc=self.motor_auto_check_protection_help)
        self.gcode.register_command('MOTOR_CHECK_PROTECTION_AFTER_HOME', self.motor_check_protection_after_home,
                                    desc=self.motor_check_protection_after_home_help)
        self.gcode.register_command('MOTOR_CLEAR_ERR_WARN_CODE', self.motor_clear_err_warn_code,
                                    desc=self.motor_clear_err_warn_code_help)
        self.gcode.register_command('MOTOR_STALL_MODE', self.motort_stall_mode, desc=self.motort_stall_mode_help)
        self.gcode.register_command('MOTOR_CHECK_CUT_POS', self.motor_check_cut_pos, desc=self.motor_check_cut_pos_help)
        self.gcode.register_command('MOTOR_READ_ALL_PIN_IO', self.motor_read_all_pin_io_status,
                                    desc=self.motor_read_all_pin_io_status_help)
        self.gcode.register_command('MOTOR_READ_PIN_IO', self.motor_read_pin_io, desc=self.motor_read_pin_io_help)
        self.gcode.register_command('TRANSPARENT_SEND', self.transparent_send_gcmd)
        self.gcode.register_command('MOTOR_ELEC_OFFSET_CALIBRATE_ALL', self.motor_elec_offset_calibrate_all,
                                    desc=self.motor_elec_offset_calibrate_all_help)
        self.gcode.register_command('MOTOR_EXTRUDER_RETRY_PROCESS', self.cmd_MOTOR_EXTRUDER_RETRY_PROCESS,
                                    desc=self.cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help)
        self.gcode.register_command('MOTOR_VERIFY_SYS_PARAM', self.verify_sys_param)
        self.gcode.register_command('MOTOR_M_UUID', self.motor_uuid)
        self.printer.register_event_handler('klippy:ready', self.find_objs)
        self.button_stall_pin_init(config)
        self.cmd_transparent_send = None
        ppins = self.printer.lookup_object('pins')
        self.enable_pin_pa9 = ppins.setup_pin('digital_out', '!PA9')
        self.enable_pin_pa9.setup_max_duration(0.)
        webhooks = self.printer.lookup_object('webhooks')
        webhooks.register_endpoint('force_stop', self.web_force_stop)
        webhooks.register_endpoint('motor_err_detail_data', self.motor_err_detail_data)
        webhooks.register_endpoint('motor_dev_uuid', self.motor_dev_uuid)
        webhooks.register_endpoint('motor_cut_detail_data', self.motor_cut_detail_data)
        webhooks.register_endpoint('motor_param_modifi_data',
                                   lambda x: x.send(self._param_modifi_data)
                                   if self._param_modifi_data else None)
        self.position_min_cut_x = config.getsection('stepper_x').getfloat('position_min')
        self.position_min_cut_y = config.getsection('stepper_y').getfloat('position_min')
        self.printer.register_event_handler('motor_control:extruder_motor_err_state',
                                            self.extruder_motor_err_state_query)
        self.printer.register_event_handler('motor_control:extruder_motor_err_clear', self.extruder_motor_err_clear)

    def find_objs(self):
        self.toolhead = self.printer.lookup_object('toolhead')

    def web_force_stop(self, web_request):
        systime = self.reactor.monotonic()
        print_time = self.enable_pin_pa9.get_mcu().estimated_print_time(systime)
        self.enable_pin_pa9.set_digital(print_time + 0.1, 0)
        self.gcode.respond_info('force stop,set !PA9 value=0')
        web_request.send({'result': 'success'})

    def force_stop(self):
        systime = self.reactor.monotonic()
        print_time = self.enable_pin_pa9.get_mcu().estimated_print_time(systime)
        self.enable_pin_pa9.set_digital(print_time + 0.1, 0)
        self.gcode.respond_info('force stop,set !PA9 value=0')

    def _build_config(self):
        self.nozzle_mcu.add_config_cmd('config_transparent oid=%d' % self.oid)

    def bytes_to_int(self, bytes_obj, is_data_obj=False):
        result = [int.from_bytes(bytes_obj, byteorder='big')] if is_data_obj else int.from_bytes(bytes_obj, byteorder='big')
        return result

    def data_pack(self, addr, cmd, data):
        auto_addr = self.printer.lookup_object('auto_addr')
        package = auto_addr.data_pack(addr, cmd, data)
        data_send = bytes([package.head]) + \
                    bytes([package.slave_addr]) + \
                    bytes([package.length]) + \
                    bytes([package.status]) + \
                    bytes([package.function_code]) + \
                    bytes(int(x) for x in package.data) + \
                    bytes([package.crc])
        return data_send

    def data_pack_extruder(self, addr, cmd, data, id_params_type=''):
        float_obj = None
        if id_params_type == 'float':
            float_obj = data[-1]
            data[-1] = int(data[-1])
        auto_addr = self.printer.lookup_object('auto_addr')
        package = auto_addr.data_pack(addr, cmd, data)
        bytes_2 = ['uint16_t', 'int16_t']
        bytes_4 = ['uint32_t', 'int32_t']
        new_data = []
        if id_params_type in bytes_2 and len(bytes([data[-1]])) == 1:
            package.length += 1
            new_data = package.data[-1].to_bytes(2, byteorder='little')
        elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 1:
            package.length += 3
            new_data = package.data[-1].to_bytes(4, byteorder='big')
        elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 2:
            package.length += 2
            new_data = package.data[-1].to_bytes(4, byteorder='big')
        elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 3:
            package.length += 1
            new_data = package.data[-1].to_bytes(4, byteorder='big')
        elif id_params_type == 'float':
            package.length += 3
            new_data = struct.pack('f', float(float_obj))
        if id_params_type == 'float' and float_obj is not None:
            package.data[-1] = float_obj
        data_send = bytes([package.head]) + \
                    bytes([package.slave_addr]) + \
                    bytes([package.length]) + \
                    bytes([package.status]) + \
                    bytes([package.function_code]) + \
                    bytes(int(x) for x in package.data[:-1]) + \
                    new_data + \
                    bytes([package.crc])
        import chelper
        ffi_main, ffi_lib = chelper.get_ffi()
        crc = ffi_lib.msgblock_485_crc8(data_send[2:-1], len(data_send[2:-1]))
        logging.info('data_send[2:-1]:%s len:%s crc:%s bytes_crc:%s' % (str(data_send[2:-1]), len(data_send[2:-1]), crc, bytes([crc])))
        result = data_send[:-1] + bytes([crc])
        return result

    def transparent_send_gcmd(self, gcmd):
        mycmd = gcmd.get('DATA', '')
        byte_string = bytes.fromhex(mycmd)
        self.cmd_transparent_send = self.nozzle_mcu.lookup_query_command(
            'transparent_send oid=%c write=%*s timeout_ms=%u', 'transparent_response oid=%c read=%*s',
            oid=self.oid, cq=None, extruder_transparent=True)
        addr = self.bytes_to_int(Motor_Addr.get(str(9)))
        cmd = self.bytes_to_int(Motor_cmd.get('set485_addr'))
        data = self.bytes_to_int(b'\x01', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', byte_string)
            params = self.cmd_transparent_send.send([self.oid, byte_string, TIMEOUT_LONG_TIME_MS])
            self.gcode.respond_info('data_send:%s 广播返回:%s' % (str(byte_string), str(params)))
        except Exception as err:
            logging.exception(err)
        self.gcode.respond_info('%s 发送结束' % mycmd)

    def motor_extruder_set485_addr(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('set485_addr'))
        data = self.bytes_to_int(b'\x01', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONG_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_read485_addr(self, gcmd):
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('read485_addr'))
        data = self.bytes_to_int(b'\x02', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONG_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get motor extruder addr:%s' % motor_status)
                return motor_status
        except Exception as err:
            logging.exception(err)
        return False

    def motor_extruder_elec_offset_calibrate(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('elec_offset_calibrate'))
        data = self.bytes_to_int(b'\x00', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONGER_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                status = ''
                result = params.get('read')[:-1]
                state = result[5:result[2] - 3 + 5]
                first_byte = state[0]
                if first_byte == 0:
                    status = '校准失败'
                elif first_byte == 1:
                    status = '校准成功'
                else:
                    status = '未知的状态返回值'
                bytes_2_5 = state[1:5]
                deg = struct.unpack('<f', bytes_2_5)[0]
                bytes_6_9 = state[5:9]
                pulse = struct.unpack('<f', bytes_6_9)[0]
                self.gcode.respond_info('电零位一键校准 status:%s, 校准结果的最大偏差:%s°, 校准结果均值:%spulse' % (status, deg, pulse))
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_version(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('version'))
        data = self.bytes_to_int(b'\x00', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                info = {'fireware_ver': '', 'cmd_system_ver': '', 'protection_ver': '', 'flash_param_ver': '', 'logger_ver': ''}
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                info['fireware_ver'] = '%s.%s.%s.%s' % (motor_status[0], motor_status[1], motor_status[2], motor_status[3])
                info['cmd_system_ver'] = '%s.%s' % (motor_status[4], motor_status[5])
                info['protection_ver'] = '%s.%s' % (motor_status[6], motor_status[7])
                info['flash_param_ver'] = '%s.%s' % (motor_status[8], motor_status[9])
                info['logger_ver'] = '%s.%s' % (motor_status[10], motor_status[11])
                ret = {}
                if data == 0:
                    ret = info
                elif data == 1:
                    ret['fireware_ver'] = info['fireware_ver']
                elif data == 2:
                    ret['cmd_system_ver'] = info['cmd_system_ver']
                elif data == 3:
                    ret['protection_ver'] = info['protection_ver']
                elif data == 4:
                    ret['flash_param_ver'] = info['flash_param_ver']
                elif data == 5:
                    ret['logger_ver'] = info['logger_ver']
                self.gcode.respond_info('获取E轴电机版本号数据: recv:%s' % str(info))
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_reboot(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('reboot'))
        data = self.bytes_to_int(b'\x00', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get recv:%s' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_encoder_calibrate_official(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('encoder_calibrate_official'))
        data = self.bytes_to_int(b'\x00', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONGER_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                status = ''
                state = result[5:result[2] - 3 + 5]
                first_byte = state[0]
                if first_byte == 12:
                    status = '校准成功'
                elif first_byte == 0:
                    status = '没有运行校准'
                elif first_byte == 4:
                    status = '正在进行自校准'
                elif first_byte == 8:
                    status = '运行校准失败'
                else:
                    status = '未知的状态返回值'
                self.gcode.respond_info('编码器磁场一键校准 status:%s' % status)
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_boot(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('boot'))
        data = self.bytes_to_int(b'\x00', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get recv:%s' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_control(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        value = gcmd.get_int('DATA', None, minval=1, maxval=12)
        data_byte = self.parse.parse_num_to_byte(value)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('control'))
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                if value == 4:
                    en_pin_state = '未知'
                    control_switch_state = '未知'
                    pwm_state = '未知'
                    if motor_status[0] == 0:
                        en_pin_state = '低'
                    elif motor_status[0] == 1:
                        en_pin_state = '高'
                    if motor_status[1] == 0:
                        control_switch_state = '关闭'
                    elif motor_status[1] == 1:
                        control_switch_state = '开启'
                    if motor_status[2] == 0:
                        pwm_state = '关闭'
                    elif motor_status[2] == 1:
                        pwm_state = '开启'
                    self.gcode.respond_info('电机控制使能状态:%s EN脚电平当前:%s, 控制器当前:%s, pwm输出当前:%s' % (motor_status, en_pin_state, control_switch_state, pwm_state))
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_protection(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        value = gcmd.get_int('DATA', None, minval=1, maxval=12)
        data_byte = self.parse.parse_num_to_byte(value)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('protection'))
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get recv:%s' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_get(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        value = gcmd.get_int('DATA', None, minval=1, maxval=12)
        data_byte = self.parse.parse_num_to_byte(value)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('get'))
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                data = value
                value = ''
                if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
                    self._stats_motor_get_value = value = struct.unpack('<f', motor_status)[0]
                elif data in (11, 12, 13, 14, 15, 16):
                    self._stats_motor_get_value = value = struct.unpack('<I', motor_status)[0]
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_flash_param(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('flash_param'))
        value = gcmd.get_int('DATA', None, minval=1, maxval=10)
        data_byte = self.parse.parse_num_to_byte(value)
        data_list = []
        data_list.append(value)
        if value == 3 or value == 4:
            data_byte += b'\x00'
            data_list.append(0)
        if value == 5 or value == 6:
            if not self.validate_id_params(gcmd):
                return
            if value == 5 and not self.validate_param(gcmd):
                return
            id = gcmd.get_int('ID', None, minval=0, maxval=65536)
            params = obj = gcmd.get('PARAMS', '')
            id_byte = self.parse.parse_num_to_byte(id)
            data_byte += id_byte
            data_list.append(id)
        if value == 5:
            if not self.validate_param_type_params(gcmd):
                return
            id_params_type = gcmd.get('PARAMS_TYPE', 'float')
            if id_params_type == 'float':
                float_bytes = struct.pack('f', float(params))
                data_byte += float_bytes
                data_list.append(float(params))
                self.gcode.respond_info('send float_bytes:%s' % float_bytes)
            elif id_params_type == 'uint16_t':
                uint16_t_bytes = struct.pack('<H', int(params))
                data_byte += uint16_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
            elif id_params_type == 'uint32_t':
                uint32_t_bytes = struct.pack('>I', int(params))
                data_byte += uint32_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
            elif id_params_type == 'int16_t':
                int16_t_bytes = struct.pack('<h', int(params))
                data_byte += int16_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
            elif id_params_type == 'int32_t':
                int32_t_bytes = struct.pack('>I', int(params))
                data_byte += int32_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        if value == 5:
            data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
        else:
            data_send = self.data_pack(addr, cmd, data_list)
        try:
            logging.info('data_send:%s', data_send)
            timeout = 8000
            params = self.cmd_transparent_send.send([self.oid, data_send, timeout])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                if value == 5:
                    self.gcode.respond_info('result:%s' % str(result))
                    recv_value = self.result_to_value(result, id_params_type)
                    if recv_value is not None:
                        self.gcode.respond_info('set:%s recv:%s success' % (obj, recv_value))
                    else:
                        self.gcode.respond_info('set:%s recv:%s failed' % (obj, recv_value))
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('读取到电机返回值:%s' % str(motor_status))
                if value == 6:
                    if motor_status and len(motor_status) == 1:
                        motor_status = [b'\x00' + motor_status]
                    if not self.validate_param_type_params(gcmd):
                        return
                    id_params_type = gcmd.get('PARAMS_TYPE', 'float')
                    if motor_status and id_params_type == 'float':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint16_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint32_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    elif motor_status and id_params_type == 'int16_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
                    elif motor_status and id_params_type == 'int32_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    else:
                        self.gcode.respond_info('flash参数操作-读取:%s' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    def motor_extruder_sys_param(self, gcmd):
        if not gcmd.get('EXTRUDER', ''):
            return False
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('sys_param'))
        value = gcmd.get_int('DATA', 1, minval=1, maxval=10)
        data_list = []
        data_list.append(value)
        data_byte = self.parse.parse_num_to_byte(value)
        if not self.validate_id_params(gcmd):
            return
        if value == 1 and not self.validate_param(gcmd):
            return
        id = gcmd.get_int('ID', -1, minval=-1, maxval=65536)
        params = obj = gcmd.get('PARAMS', '')
        if id > -1:
            id_byte = self.parse.parse_num_to_byte(id)
            data_list.append(id)
            data_byte += id_byte
        if value == 1:
            if not self.validate_param_type_params(gcmd):
                return
            id_params_type = gcmd.get('PARAMS_TYPE', 'float')
            if id_params_type == 'float':
                float_bytes = struct.pack('f', float(params))
                data_byte += float_bytes
                data_list.append(float(params))
                self.gcode.respond_info('send float_bytes:%s' % float_bytes)
            elif id_params_type == 'uint16_t':
                uint16_t_bytes = struct.pack('<H', int(params))
                data_byte += uint16_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
            elif id_params_type == 'uint32_t':
                uint32_t_bytes = struct.pack('>I', int(params))
                data_byte += uint32_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
            elif id_params_type == 'int16_t':
                int16_t_bytes = struct.pack('<h', int(params))
                data_byte += int16_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
            elif id_params_type == 'int32_t':
                int32_t_bytes = struct.pack('>I', int(params))
                data_byte += int32_t_bytes
                data_list.append(int(params))
                self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        if value == 1:
            data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
        else:
            data_send = self.data_pack(addr, cmd, data_list)
        try:
            logging.info('data_send:%s', data_send)
            timeout = 8000
            params = self.cmd_transparent_send.send([self.oid, data_send, timeout])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                if value == 1:
                    self.gcode.respond_info('result:%s' % str(result))
                    recv_value = self.result_to_value(result, id_params_type)
                    if recv_value is not None:
                        self.gcode.respond_info('set:%s recv:%s success' % (obj, recv_value))
                    else:
                        self.gcode.respond_info('set:%s recv:%s failed' % (obj, recv_value))
                motor_status = result[5:result[2] - 3 + 5]
                if value == 2:
                    if motor_status and len(motor_status) == 1:
                        motor_status = [b'\x00' + motor_status]
                    if not self.validate_param_type_params(gcmd):
                        return
                    id_params_type = gcmd.get('PARAMS_TYPE', 'float')
                    if motor_status and id_params_type == 'float':
                        self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint16_t':
                        self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint32_t':
                        self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    elif motor_status and id_params_type == 'int16_t':
                        self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
                    elif motor_status and id_params_type == 'int32_t':
                        self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    else:
                        self.gcode.respond_info('sys参数操作-读取:%s' % motor_status)
                elif value == 3:
                    if motor_status[0] == 0:
                        self.gcode.respond_info('sys参数操作-更新:%s 失败' % motor_status)
                    if motor_status[0] == 1:
                        self.gcode.respond_info('sys参数操作-更新:%s 成功' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    motor_read_pin_io_help = 'MOTOR_READ_PIN_IO PIN=PB15 读取单个PIN脚IO状态'
    def motor_read_pin_io(self, gcmd):
        pin = gcmd.get('PIN')
        toolhead = self.printer.lookup_object('toolhead')
        oid = toolhead.kin.rails[2].steppers[0]._oid
        cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
                                                       'gpio_status oid=%c status=%c',
                                                       oid=oid)
        result = cmd_query_gpio.send([oid, pin])
        self.gcode.respond_info(str(result))

    def motor_pin_init(self):
        self.motor_x_dir = None
        self.motor_x_step = None
        self.motor_x_stall = None
        self.motor_y_dir = None
        self.motor_y_step = None
        self.motor_y_stall = None
        self.motor_z_dir = None
        self.motor_z_step = None
        self.motor_z_stall = None
        self.motor_z1_dir = None
        self.motor_z1_step = None
        self.motor_z1_stall = None
        self.motor_e_stall = None

    def motor_x_init(self, config):
        ppins = self.printer.lookup_object('pins')
        self.motor_x_stall = config.get('motor_x_stall')
        self.motor_x_dir_info = config.getlist('motor_x_dir')
        self.motor_x_step_info = config.getlist('motor_x_step')
        self.motor_x_dir = ppins.setup_pin('digital_out', self.motor_x_dir_info[0])
        self.motor_x_step = ppins.setup_pin('digital_out', self.motor_x_step_info[0])
        self.motor_x_dir.setup_max_duration(0.)
        self.motor_x_step.setup_max_duration(0.)

    def motor_y_init(self, config):
        ppins = self.printer.lookup_object('pins')
        self.motor_y_stall = config.get('motor_y_stall')
        self.motor_y_dir_info = config.getlist('motor_y_dir')
        self.motor_y_step_info = config.getlist('motor_y_step')
        self.motor_y_dir = ppins.setup_pin('digital_out', self.motor_y_dir_info[0])
        self.motor_y_step = ppins.setup_pin('digital_out', self.motor_y_step_info[0])
        self.motor_y_dir.setup_max_duration(0.)
        self.motor_y_step.setup_max_duration(0.)

    def motor_z_init(self, config):
        ppins = self.printer.lookup_object('pins')
        self.motor_z_stall = config.get('motor_z_stall')
        self.motor_z_dir_info = config.getlist('motor_z_dir')
        self.motor_z_step_info = config.getlist('motor_z_step')
        self.motor_z_dir = ppins.setup_pin('digital_out', self.motor_z_dir_info[0])
        self.motor_z_step = ppins.setup_pin('digital_out', self.motor_z_step_info[0])
        self.motor_z_dir.setup_max_duration(0.)
        self.motor_z_step.setup_max_duration(0.)

    def motor_z1_init(self, config):
        ppins = self.printer.lookup_object('pins')
        self.motor_z1_stall = config.get('motor_z1_stall')
        self.motor_z1_dir_info = config.getlist('motor_z1_dir')
        self.motor_z1_step_info = config.getlist('motor_z1_step')
        self.motor_z1_dir = ppins.setup_pin('digital_out', self.motor_z1_dir_info[0])
        self.motor_z1_step = ppins.setup_pin('digital_out', self.motor_z1_step_info[0])
        self.motor_z1_dir.setup_max_duration(0.)
        self.motor_z1_step.setup_max_duration(0.)

    def motor_e_init(self, config):
        self.motor_e_stall = config.get('motor_e_stall')

    def verify_sys_param(self, _=None):
        def parsing_response(value_, result_value_bytes_):
            result_value_ = None
            if value_.value_type == 'float':
                if len(result_value_bytes_) == 4:
                    result_value_ = struct.unpack('f', result_value_bytes_)[0]
            elif value_.value_type == 'uint16_t':
                if len(result_value_bytes_) == 2:
                    result_value_ = struct.unpack('<H', result_value_bytes_)[0]
            elif value_.value_type == 'uint32_t':
                if len(result_value_bytes_) == 4:
                    result_value_ = struct.unpack('>I', result_value_bytes_)[0]
            elif value_.value_type == 'int16_t':
                if len(result_value_bytes_) == 2:
                    result_value_ = struct.unpack('<h', result_value_bytes_)[0]
            elif value_.value_type == 'int32_t':
                if len(result_value_bytes_) == 4:
                    result_value_ = struct.unpack('>I', result_value_bytes_)[0]
            return result_value_

        motor_valid_addr_list = [MOTOR_NAME_TO_NUM[stepper] for stepper in MOTOR_NAME_TO_NUM
                                 if getattr(self, f'motor_{stepper}_stall')]
        for stepper in motor_valid_addr_list:
            logging.info(f'update_flash_param stepper:{stepper}')
            for key, value in self.motor_params_table[MOTOR_NUM_TO_NAME[stepper]].items():
                if not value.configurable:
                    logging.info(f'update_flash_param key:{key} value:{value.value_id} is not configurable')
                    continue
                if not value.override:
                    logging.info(f'update_flash_param key:{key} value:{value.value_id} is not need override')
                    continue
                result = None
                for i in range(3):
                    result = self._motor_sys_param(num=stepper, data=2,
                                                   id_byte=self.parse.parse_num_to_byte(value.value_id),
                                                   id_params_type=value.value_type)
                    if result:
                        break
                if not result:
                    logging.warning(f'update_flash_param key:{key} value:{value.value_id} result is None')
                    continue
                result_value_bytes = result[5:result[2] - 3 + 5]
                if not result_value_bytes:
                    logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value_bytes is None')
                    continue
                result_value = parsing_response(value, result_value_bytes)
                if result_value is None:
                    logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value is None')
                    continue
                if value.value_id in (9, 10, 25):
                    logging.info(f'stepper:{stepper} key:{key} precision:{value.tolerance}  value:{value.value_id} result_value:{result_value} read success')
                    continue
                if math.isclose(result_value, value.value, abs_tol=value.tolerance):
                    continue
                _record = {'stepper': MOTOR_NUM_TO_NAME[int(stepper)],
                           'key': key,
                           'precision': value.tolerance,
                           'value_id': value.value_id,
                           'original_value': result_value,
                           'modifi_value': value.value}
                self._param_modifi_data[MOTOR_NUM_TO_NAME[int(stepper)]].append(_record)
                logging.info(f'stepper:{stepper} key:{key} precision:{value.tolerance}  value:{value.value_id} result_value:{result_value} is not close to configured value:{value.value}')
                result = None
                for i in range(3):
                    result = self._motor_sys_param(num=stepper, data=1,
                                                   id_byte=self.parse.parse_num_to_byte(value.value_id),
                                                   id_params_type=value.value_type, params=value.value)
                    if not result:
                        continue
                    result_value = parsing_response(value, result[5:result[2] - 3 + 5])
                    logging.info(f'update_flash_param key:{key} value:{value.value_id} result_value:{result_value} write success')
                    break
                if not result:
                    logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value:{result_value} write failed')
            logging.info('Updata param')
            self._motor_sys_param(num=stepper, data=3)

    def motor_init(self, config):
        for obj in self.motor_closed_loop:
            init_method = getattr(self, f'motor_{obj}_init', None)
            if init_method:
                init_method(config)

        class MotorFlashParam:
            def __init__(self, value_id: int, value: Number, min_value: Number = None,
                         max_value: Number = None, value_type: str = 'float',
                         tolerance: float = 1e-06, configurable: bool = False,
                         scope: Tuple[Number] = (float('-inf'), float('inf')),
                         reference_value: Number = None, override: bool = False):
                self.value_id = value_id
                self.value = value
                self.min_value = min_value
                self.max_value = max_value
                self.value_type = value_type
                self.tolerance = tolerance
                self.configurable = configurable
                self.scope = scope
                self.reference_value = reference_value
                self.override = override

        def init_system_params():
            """
            初始化系统参数
            :return:
            """
            for stepper, sys_params_table in self.motor_params_table.items():
                for key, value in sys_params_table.items():
                    config_value = config.get(f'{stepper}_{key}', None)
                    if config_value is not None or value.value_id in (9, 10, 25):
                        value.override = True
                    else:
                        config_value = value.value
                    config_value_eval = eval(str(config_value))
                    value.value = config_value_eval

        motor_valid_addr_list = [stepper for stepper in MOTOR_NAME_TO_NUM
                                 if getattr(self, f'motor_{stepper}_stall', None)]
        for stepper in motor_valid_addr_list:
            self.motor_params_table[stepper] = {
                'param_flash_param_version': MotorFlashParam(value=518, value_type='uint16_t', value_id=0),
                'param_boot_key': MotorFlashParam(value=17030, value_type='uint16_t', value_id=1),
                'param_flash_key_write_retries_num': MotorFlashParam(value=5, value_type='uint16_t', value_id=2),
                'param_system_startup_delay_ms': MotorFlashParam(value=100, value_type='uint16_t', value_id=3),
                'param_pwm_period_s': MotorFlashParam(value=3.5e-05, value_type='float', min_value=0, value_id=4),
                'param_task_period_s': MotorFlashParam(value=0.00014, value_type='float', value_id=5),
                'param_use_default_param': MotorFlashParam(value=0, value_type='uint16_t', value_id=6),
                'param_singleturn_control_mode': MotorFlashParam(value=1, value_type='uint16_t', value_id=7),
                'param_elec_angle_calibration_standar_deg': MotorFlashParam(value=15.0, value_type='float', min_value=0, value_id=8),
                'param_elec_offset': MotorFlashParam(value=282.4, value_type='float', configurable=True, value_id=9),
                'param_phase_order_invert': MotorFlashParam(value=0, value_type='int16_t', configurable=True, value_id=10),
                'param_emergency_pin_mode': MotorFlashParam(value=1, value_type='uint16_t', value_id=11),
                'param_stall_mode': MotorFlashParam(value=2, value_type='uint16_t', configurable=True, value_id=12),
                'param_stall_cur_A': MotorFlashParam(value=0.7, value_type='float', min_value=0, configurable=True, value_id=13),
                'param_stall_pos_err_rad': MotorFlashParam(value=0.015, value_type='float', configurable=True, value_id=14),
                'param_calibration_dir': MotorFlashParam(value=-1, value_type='int16_t', value_id=15),
                'param_encoder_cal_count_max': MotorFlashParam(value=200, value_type='int32_t', value_id=16),
                'param_encoder_read_count': MotorFlashParam(value=10, value_type='uint16_t', value_id=17),
                'param_delay_ms_per_step': MotorFlashParam(value=10, value_type='uint16_t', value_id=18),
                'param_delay_ms_per_read': MotorFlashParam(value=1, value_type='uint16_t', value_id=19),
                'param_ud_cal_set': MotorFlashParam(value=0.15, value_type='float', configurable=True, value_id=20),
                'param_motion_dir': MotorFlashParam(value=1, value_type='float', configurable=True, value_id=21),
                'param_encoder_calibtate_official_cal_count_max': MotorFlashParam(value=6400, value_type='uint32_t', value_id=22),
                'param_encoder_calibtate_official_ud_cal_set': MotorFlashParam(value=0.15, value_type='float', configurable=True, value_id=23),
                'param_encoder_calibration_round_count': MotorFlashParam(value=40, value_type='uint32_t', value_id=24),
                'param_elec_offset_err_deg': MotorFlashParam(value=3.8, value_type='float', configurable=True, value_id=25),
                'driver_board_param_power_supply_V': MotorFlashParam(value=24, value_type='float', value_id=26),
                'driver_board_param_adc_ref_V': MotorFlashParam(value=3.3, value_type='float', value_id=27),
                'driver_board_param_amp_gain': MotorFlashParam(value=20, value_type='float', value_id=28),
                'driver_board_param_power_voltage_sample_gain': MotorFlashParam(value=11.234, value_type='float', value_id=29),
                'driver_board_param_R_of_current_sample_ohm': MotorFlashParam(value=0.05, value_type='float', value_id=30),
                'driver_board_param_adc_calibration_start_index': MotorFlashParam(value=100, value_type='int16_t', value_id=31),
                'driver_board_param_adc_calibration_buffer_size': MotorFlashParam(value=3000, value_type='int16_t', value_id=32),
                'driver_board_param_led_toggle_period_s': MotorFlashParam(value=0.5, value_type='float', value_id=33),
                'driver_board_param_current_dir': MotorFlashParam(value=-1, value_type='float', value_id=34),
                'driver_board_param_pwm_output_en': MotorFlashParam(value=0, value_type='float', value_id=35),
                'driver_board_param_mos_Ron': MotorFlashParam(value=0.2, value_type='float', value_id=36),
                'driver_board_param_mos_deadtime': MotorFlashParam(value=2.5e-07, value_type='float', value_id=37),
                'driver_board_param_mos_rise_fall_time': MotorFlashParam(value=1.5e-07, value_type='float', value_id=38),
                'driver_board_param_mos_max_peak_current': MotorFlashParam(value=6.0, value_type='float', value_id=39),
                'driver_board_param_mos_max_continuous_current': MotorFlashParam(value=4.0, value_type='float', value_id=40),
                'motor_param_R': MotorFlashParam(value=0.6, value_type='float', configurable=True, value_id=41),
                'motor_param_L': MotorFlashParam(value=0.001, value_type='float', configurable=True, value_id=42),
                'motor_param_Ke': MotorFlashParam(value=0.101859, value_type='float', configurable=True, value_id=43),
                'motor_param_Kt': MotorFlashParam(value=0.32, value_type='float', value_id=44),
                'motor_param_mass': MotorFlashParam(value=0.06, value_type='float', value_id=45),
                'motor_param_J': MotorFlashParam(value=0.01, value_type='float', value_id=46),
                'motor_param_B': MotorFlashParam(value=0.01, value_type='float', value_id=47),
                'motor_param_stepping_angle_degree': MotorFlashParam(value=1.8, value_type='float', value_id=48),
                'motor_param_phase_nums': MotorFlashParam(value=2, value_type='uint16_t', value_id=49),
                'motor_param_pole_pair': MotorFlashParam(value=50, value_type='uint16_t', value_id=50),
                'motor_param_power_supply': MotorFlashParam(value=24, value_type='float', value_id=51),
                'motor_param_rated_voltage': MotorFlashParam(value=2.5, value_type='float', value_id=52),
                'motor_param_rated_current': MotorFlashParam(value=1.5, value_type='float', value_id=53),
                'motor_param_maximum_holding_torque': MotorFlashParam(value=70, value_type='float', value_id=54),
                'encoder_param_direction': MotorFlashParam(value=1, value_type='int32_t', value_id=55),
                'encoder_param_encoder_bit': MotorFlashParam(value=15, value_type='uint32_t', value_id=56),
                'encoder_param_encoder_max_pulse': MotorFlashParam(value=32768, value_type='int32_t', value_id=57),
                'encoder_param_fake_encoder_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=58),
                'encoder_param_fake_encoder_step': MotorFlashParam(value=-1, value_type='float', value_id=59),
                'mcu_param_sysclk_hz': MotorFlashParam(value=144000000, value_type='uint32_t', value_id=60),
                'mcu_param_HSE_hz': MotorFlashParam(value=12000000, value_type='uint32_t', value_id=61),
                'mcu_param_uart_baudrate': MotorFlashParam(value=230400, value_type='uint32_t', value_id=62),
                'mcu_param_input_pulse_counter_trigger_mode': MotorFlashParam(value=1, value_type='uint16_t', value_id=63),
                'mcu_param_input_pulse_counter_filter_level': MotorFlashParam(value=4, value_type='uint16_t', value_id=64),
                'controller_param_control_algorithm': MotorFlashParam(value=1, value_type='uint16_t', value_id=65),
                'controller_param_en_feedforward_idiq': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=66),
                'controller_param_en_feedforward_uduq': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=67),
                'controller_pos_loop_pid_param_en': MotorFlashParam(value=1, value_type='uint16_t', value_id=68),
                'controller_pos_loop_pid_param_bypass': MotorFlashParam(value=0, value_type='uint16_t', value_id=69),
                'controller_pos_loop_pid_param_kp': MotorFlashParam(value=300.0, value_type='float', configurable=True, value_id=70),
                'controller_pos_loop_pid_param_ki': MotorFlashParam(value=0.0, value_type='float', value_id=71),
                'controller_pos_loop_pid_param_kd': MotorFlashParam(value=0.0, value_type='float', value_id=72),
                'controller_pos_loop_pid_param_kc': MotorFlashParam(value=0.0, value_type='float', value_id=73),
                'controller_pos_loop_pid_ud_filter_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=74),
                'controller_pos_loop_pid_ud_filter_param_fc': MotorFlashParam(value=1000, value_type='float', value_id=75),
                'controller_pos_loop_pid_param_limit_ui': MotorFlashParam(value=0, value_type='float', value_id=76),
                'controller_pos_loop_pid_parma_limit_out': MotorFlashParam(value=314.1592653589, value_type='float', value_id=77),
                'controller_pos_loop_pid_fal_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=78),
                'controller_pos_loop_pid_fal_param_a': MotorFlashParam(value=1.0, value_type='float', value_id=79),
                'controller_pos_loop_pid_fal_param_d': MotorFlashParam(value=1, value_type='float', value_id=80),
                'controller_pos_loop_pid_fal_param_zoom': MotorFlashParam(value=0.01, value_type='float', value_id=81),
                'controller_pos_loop_pid_fal_param_section_nums': MotorFlashParam(value=5, value_type='uint16_t', value_id=82),
                'controller_pos_loop_pid_fal_param_inteval_gain': MotorFlashParam(value=3, value_type='float', value_id=83),
                'controller_spd_loop_pid_param_en': MotorFlashParam(value=1, value_type='uint16_t', value_id=84),
                'controller_spd_loop_pid_param_bypass': MotorFlashParam(value=0, value_type='uint16_t', value_id=85),
                'controller_spd_loop_pid_param_kp': MotorFlashParam(value=0.025, value_type='float', configurable=True, value_id=86),
                'controller_spd_loop_pid_param_ki': MotorFlashParam(value=8, value_type='float', configurable=True, value_id=87),
                'controller_spd_loop_pid_param_kd': MotorFlashParam(value=0.0, value_type='float', value_id=88),
                'controller_spd_loop_pid_param_kc': MotorFlashParam(value=0.5, value_type='float', configurable=True, value_id=89),
                'controller_spd_loop_pid_ud_filter_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=90),
                'controller_spd_loop_pid_ud_filter_param_fc': MotorFlashParam(value=1000, value_type='float', value_id=91),
                'controller_spd_loop_pid_param_limit_ui': MotorFlashParam(value=5.5, value_type='float', value_id=92),
                'controller_spd_loop_pid_parma_limit_out': MotorFlashParam(value=5.5, value_type='float', value_id=93),
                'controller_spd_loop_pid_fal_param_en': MotorFlashParam(value=0, value_type='uint16_t', configurable=True, value_id=94),
                'controller_spd_loop_pid_fal_param_a': MotorFlashParam(value=0.7, value_type='float', configurable=True, value_id=95),
                'controller_spd_loop_pid_fal_param_d': MotorFlashParam(value=1, value_type='float', value_id=96),
                'controller_spd_loop_pid_fal_param_zoom': MotorFlashParam(value=0.1, value_type='float', configurable=True, value_id=97),
                'controller_spd_loop_pid_fal_param_section_nums': MotorFlashParam(value=6, value_type='uint16_t', value_id=98),
                'controller_spd_loop_pid_fal_param_inteval_gain': MotorFlashParam(value=4, value_type='float', value_id=99),
                'controller_cur_loop_pid_param_en': MotorFlashParam(value=1, value_type='uint16_t', value_id=100),
                'controller_cur_loop_pid_param_bypass': MotorFlashParam(value=0, value_type='uint16_t', value_id=101),
                'controller_cur_loop_pid_param_kp': MotorFlashParam(value=2.5, value_type='float', configurable=True, value_id=102),
                'controller_cur_loop_pid_param_ki': MotorFlashParam(value=200.0, value_type='float', configurable=True, value_id=103),
                'controller_cur_loop_pid_param_kd': MotorFlashParam(value=0.0, value_type='float', value_id=104),
                'controller_cur_loop_pid_param_kc': MotorFlashParam(value=0.5, value_type='float', configurable=True, value_id=105),
                'controller_cur_loop_pid_ud_filter_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=106),
                'controller_cur_loop_pid_ud_filter_param_fc': MotorFlashParam(value=1000, value_type='float', value_id=107),
                'controller_cur_loop_pid_param_limit_ui': MotorFlashParam(value=1.0, value_type='float', value_id=108),
                'controller_cur_loop_pid_parma_limit_out': MotorFlashParam(value=1.0, value_type='float', value_id=109),
                'controller_cur_loop_pid_fal_param_en': MotorFlashParam(value=0, value_type='uint16_t', configurable=True, value_id=110),
                'controller_cur_loop_pid_fal_param_a': MotorFlashParam(value=1.3, value_type='float', configurable=True, value_id=111),
                'controller_cur_loop_pid_fal_param_d': MotorFlashParam(value=1, value_type='float', value_id=112),
                'controller_cur_loop_pid_fal_param_zoom': MotorFlashParam(value=0.25, value_type='float', configurable=True, value_id=113),
                'controller_cur_loop_pid_fal_param_section_nums': MotorFlashParam(value=5, value_type='uint16_t', value_id=114),
                'controller_cur_loop_pid_fal_param_inteval_gain': MotorFlashParam(value=3, value_type='float', value_id=115),
                'controller_leso_param_b0k': MotorFlashParam(value=1, value_type='float', configurable=True, value_id=116),
                'controller_leso_param_b0': MotorFlashParam(value=6000, value_type='float', value_id=117),
                'controller_leso_param_z3k': MotorFlashParam(value=0, value_type='float', configurable=True, value_id=118),
                'controller_leso_param_wp': MotorFlashParam(value=4000, value_type='float', configurable=True, value_id=119),
                'controller_leso_param_ws': MotorFlashParam(value=4000, value_type='float', configurable=True, value_id=120),
                'controller_leso_param_wd': MotorFlashParam(value=400, value_type='float', configurable=True, value_id=121),
                'controller_fwc_param_en': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=122),
                'controller_fwc_param_I_max': MotorFlashParam(value=5.5, value_type='float', configurable=True, value_id=123),
                'controller_fwc_param_L': MotorFlashParam(value=0.001, value_type='float', value_id=124),
                'controller_fwc_param_phi_e': MotorFlashParam(value=0.00203718, value_type='float', value_id=125),
                'controller_fwc_param_pole_pair': MotorFlashParam(value=50, value_type='uint16_t', value_id=126),
                'controller_fwc_param_wm_base': MotorFlashParam(value=100, value_type='float', configurable=True, value_id=127),
                'controller_cur_filter_param_en': MotorFlashParam(value=0, value_type='uint16_t', configurable=True, value_id=128),
                'controller_cur_filter_param_Ts': MotorFlashParam(value=0, value_type='float', value_id=129),
                'controller_cur_filter_param_fc': MotorFlashParam(value=6000, value_type='float', configurable=True, value_id=130),
                'controller_z3_filter_binary_second_order_param_en': MotorFlashParam(value=1, value_type='uint16_t', value_id=131),
                'controller_z3_filter_binary_second_order_param_fc': MotorFlashParam(value=2000, value_type='float', value_id=132),
                'controller_z3_filter_binary_second_order_param_depth': MotorFlashParam(value=0.5, value_type='float', value_id=133),
                'controller_z3_filter_binary_second_order_param_zeta_0N': MotorFlashParam(value=0.2, value_type='float', value_id=134),
                'controller_z3_filter_binary_second_order_param_zeta_0D': MotorFlashParam(value=0.5, value_type='float', value_id=135),
                'controller_spd_out_filter_binary_second_order_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=136),
                'controller_spd_out_filter_binary_second_order_param_fc': MotorFlashParam(value=10000, value_type='float', value_id=137),
                'controller_spd_out_filter_binary_second_order_param_depth': MotorFlashParam(value=0.3333333333333333, value_type='float', value_id=138),
                'controller_spd_out_filter_binary_second_order_param_zeta_0N': MotorFlashParam(value=0.3, value_type='float', value_id=139),
                'controller_spd_out_filter_binary_second_order_param_zeta_0D': MotorFlashParam(value=0.5, value_type='float', value_id=140),
                'controller_td_param_en': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=141),
                'controller_td_param_h0_gain_h': MotorFlashParam(value=20.0, value_type='float', configurable=True, value_id=142),
                'controller_td_fhan_param_f0': MotorFlashParam(value=1000.0, value_type='float', configurable=True, value_id=143),
                'controller_td_param_d_gain': MotorFlashParam(value=1.0, value_type='float', configurable=True, value_id=144),
                'controller_td_param_dd_gain': MotorFlashParam(value=0.0, value_type='float', configurable=True, value_id=145),
                'controller_spd_out_filter_notch_0_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=146),
                'controller_spd_out_filter_notch_0_param_f0': MotorFlashParam(value=10000, value_type='float', value_id=147),
                'controller_spd_out_filter_notch_0_param_f_width': MotorFlashParam(value=30, value_type='float', value_id=148),
                'controller_spd_out_filter_notch_0_param_depth': MotorFlashParam(value=0.5, value_type='float', value_id=149),
                'controller_spd_out_filter_notch_1_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=150),
                'controller_spd_out_filter_notch_1_param_f0': MotorFlashParam(value=120, value_type='float', value_id=151),
                'controller_spd_out_filter_notch_1_param_f_width': MotorFlashParam(value=20, value_type='float', value_id=152),
                'controller_spd_out_filter_notch_1_param_depth': MotorFlashParam(value=0.5, value_type='float', value_id=153),
                'controller_spd_out_filter_notch_2_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=154),
                'controller_spd_out_filter_notch_2_param_f0': MotorFlashParam(value=30, value_type='float', value_id=155),
                'controller_spd_out_filter_notch_2_param_f_width': MotorFlashParam(value=10, value_type='float', value_id=156),
                'controller_spd_out_filter_notch_2_param_depth': MotorFlashParam(value=0.5, value_type='float', value_id=157),
                'controller_motor_ripple_compensator_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=158),
                'controller_motor_ripple_compensator_sin_coeffs_0_term_A': MotorFlashParam(value=0, value_type='float', value_id=159),
                'controller_motor_ripple_compensator_sin_coeffs_0_term_n': MotorFlashParam(value=0, value_type='float', value_id=160),
                'controller_motor_ripple_compensator_sin_coeffs_0_term_phi': MotorFlashParam(value=0, value_type='float', value_id=161),
                'controller_motor_ripple_compensator_sin_coeffs_1_term_A': MotorFlashParam(value=0, value_type='float', value_id=162),
                'controller_motor_ripple_compensator_sin_coeffs_1_term_n': MotorFlashParam(value=0, value_type='float', value_id=163),
                'controller_motor_ripple_compensator_sin_coeffs_1_term_phi': MotorFlashParam(value=0, value_type='float', value_id=164),
                'controller_motor_ripple_compensator_sin_coeffs_2_term_A': MotorFlashParam(value=0, value_type='float', value_id=165),
                'controller_motor_ripple_compensator_sin_coeffs_2_term_n': MotorFlashParam(value=0, value_type='float', value_id=166),
                'controller_motor_ripple_compensator_sin_coeffs_2_term_phi': MotorFlashParam(value=0, value_type='float', value_id=167),
                'flash_manager_param_checksum_restore_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=168),
                'logger_param_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=169),
                'logger_param_continuous_send': MotorFlashParam(value=0, value_type='uint16_t', value_id=170),
                'logger_param_sample_interval_n': MotorFlashParam(value=0, value_type='uint16_t', value_id=171),
                'logger_param_n_pack_to_send': MotorFlashParam(value=0, value_type='uint32_t', value_id=172),
                'protection_param_protect_en': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=173),
                'protection_param_protect_report': MotorFlashParam(value=0, value_type='uint16_t', value_id=174),
                'protection_param_err_code_mask': MotorFlashParam(value=4294952959, value_type='uint32_t', value_id=175),
                'protection_param_warning_code_mask': MotorFlashParam(value=4294967295, value_type='uint32_t', value_id=176),
                'protection_param_encoder_mutation_coefficient_upper': MotorFlashParam(value=0.5, value_type='float', value_id=177),
                'protection_param_encoder_mutation_coefficient_lower': MotorFlashParam(value=0.1, value_type='float', value_id=178),
                'protection_param_prt_peak_cur_A': MotorFlashParam(value=999.0, value_type='float', configurable=True, value_id=179),
                'protection_param_prt_continuous_cur_A': MotorFlashParam(value=4.0, value_type='float', configurable=True, value_id=180),
                'protection_param_prt_continuous_time_s': MotorFlashParam(value=1.0, value_type='float', configurable=True, value_id=181),
                'protection_param_prt_over_speed_rad_s': MotorFlashParam(value=314.1592653589793, value_type='float', configurable=True, value_id=182),
                'protection_param_prt_over_speed_time_s': MotorFlashParam(value=0.1, value_type='float', configurable=True, value_id=183),
                'protection_param_pos_over_limit_max_rad': MotorFlashParam(value=999, value_type='float', value_id=184),
                'protection_param_pos_over_limit_min_rad': MotorFlashParam(value=-999, value_type='float', value_id=185),
                'protection_param_prt_cmd_mutation_turn': MotorFlashParam(value=0.1, value_type='float', value_id=186),
                'protection_param_prt_track_max_err': MotorFlashParam(value=0.1, value_type='float', configurable=True, value_id=187),
                'protection_param_prt_track_err_time': MotorFlashParam(value=0.1, value_type='float', configurable=True, value_id=188),
                'protection_param_power_voltage_min': MotorFlashParam(value=20.0, value_type='float', configurable=True, value_id=189),
                'protection_param_mcu_temp_max': MotorFlashParam(value=115.0, value_type='float', configurable=True, value_id=190),
                'protection_err_code_backup': MotorFlashParam(value=0, value_type='uint32_t', value_id=191),
                'protection_warning_code_backup': MotorFlashParam(value=0, value_type='uint32_t', value_id=192),
                'chopper_param_chopper_mode': MotorFlashParam(value=1, value_type='uint16_t', value_id=193),
                'chopper_param_svpwm_mode': MotorFlashParam(value=1, value_type='uint16_t', value_id=194),
                'chopper_param_base_pwm': MotorFlashParam(value=0.0, value_type='float', value_id=195),
                'chopper_param_offset_pwm_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=196),
                'chopper_param_offset_pwm': MotorFlashParam(value=0.02, value_type='float', value_id=197),
                'chopper_param_hybrid_decay_ratio': MotorFlashParam(value=999999999, value_type='float', value_id=198),
                'step_controller_param_pulse_count_max': MotorFlashParam(value=65000, value_type='uint16_t', value_id=199),
                'step_controller_param_subdivision': MotorFlashParam(value=16, value_type='uint16_t', configurable=True, value_id=200),
                'step_controller_param_pulse_trim_en': MotorFlashParam(value=0, value_type='uint16_t', value_id=201),
                'step_controller_param_trim_action_period': MotorFlashParam(value=10, value_type='uint16_t', value_id=202),
                'step_controller_param_extra_trim_pulse': MotorFlashParam(value=10, value_type='uint16_t', value_id=203),
                'cmd_int_param_char_cmd_support': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=204),
                'system_id_RL_param_param_uin_startup': MotorFlashParam(value=0.06, value_type='float', value_id=205),
                'system_id_RL_param_param_uin_calibrate': MotorFlashParam(value=0.15, value_type='float', value_id=206),
                'system_id_RL_param_param_current_stable_err_condition': MotorFlashParam(value=0.005, value_type='float', value_id=207),
                'system_id_RL_param_param_current_buff_size': MotorFlashParam(value=500, value_type='uint16_t', value_id=208),
                'system_id_RL_param_param_current_err_size': MotorFlashParam(value=20, value_type='uint16_t', value_id=209),
                'system_id_RL_param_param_prepare_time': MotorFlashParam(value=5000, value_type='uint16_t', value_id=210),
                'system_id_RL_param_param_normal_R_range_min': MotorFlashParam(value=0.1, value_type='float', value_id=211),
                'system_id_RL_param_param_normal_R_range_max': MotorFlashParam(value=100, value_type='float', value_id=212),
                'system_id_RL_param_param_normal_L_range_min': MotorFlashParam(value=1e-06, value_type='float', value_id=213),
                'system_id_RL_param_normal_L_range_max': MotorFlashParam(value=1.0, value_type='float', value_id=214),
                'motor_phase_check_param_run_on_startup': MotorFlashParam(value=1, value_type='uint16_t', value_id=215),
                'motor_phase_check_param_motor_resistance_tolerance_standar_percent': MotorFlashParam(value=30, value_type='float', value_id=216),
                'zazen_param_zazen_en': MotorFlashParam(value=1, value_type='uint16_t', configurable=True, value_id=217),
                'zazen_param_zazen_trigger_time_s': MotorFlashParam(value=1.0, value_type='float', configurable=True, value_id=218),
                'zazen_param_zazen_gain_pos_kp': MotorFlashParam(value=1.0, value_type='float', value_id=219),
                'zazen_param_zazen_gain_spd_kp': MotorFlashParam(value=0.5, value_type='float', configurable=True, value_id=220),
                'zazen_param_zazen_gain_spd_ki': MotorFlashParam(value=0.5, value_type='float', configurable=True, value_id=221),
                'zazen_param_zazen_gain_cur_kp': MotorFlashParam(value=1.0, value_type='float', configurable=True, value_id=222),
                'zazen_param_zazen_gain_cur_ki': MotorFlashParam(value=1.0, value_type='float', configurable=True, value_id=223),
                'param_flash_key': MotorFlashParam(value=23333, value_type='uint16_t', value_id=224),
                'param_flash_checksum': MotorFlashParam(value=0, value_type='uint16_t', value_id=225),
                'stall_pos_err_rad_for_slicer': MotorFlashParam(value=0.016375, value_type='float', configurable=True, value_id=226),
            }
        init_system_params()

    def button_stall_pin_init(self, config):
        buttons = self.printer.load_object(config, 'buttons')
        for obj in self.motor_closed_loop:
            if obj == 'x':
                buttons.register_buttons([self.motor_x_stall], self._button_handler_x)
            elif obj == 'y':
                buttons.register_buttons([self.motor_y_stall], self._button_handler_y)
            elif obj == 'z':
                buttons.register_buttons([self.motor_z_stall], self._button_handler_z)
            elif obj == 'z1':
                buttons.register_buttons([self.motor_z1_stall], self._button_handler_z1)
            elif obj == 'e':
                buttons.register_buttons([self.motor_e_stall], self._button_handler_e)

    def extruder_motor_err_state_query(self):
        if not self.is_ready:
            return
        is_extruder = True
        error_code_flag = False
        warning_code_flag = False
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        num = 5
        data_byte = self.parse.parse_num_to_byte(11)
        addr = self.bytes_to_int(Motor_Addr.get('1'))
        cmd = self.bytes_to_int(Motor_cmd.get('protection'))
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        logging.info('data_send:%s', data_send)
        params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
        self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
        result = params.get('read')[:-1]
        if result:
            motor_status = result[5:result[2] - 3 + 5]
            binary_str = ''
            for byte_obj in motor_status:
                binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
            error_code = binary_str[0:32]
            warning_code = binary_str[32:]
            if '1' in error_code and error_code not in self.motor_error_code[str(num)]:
                for i in range(len(error_code)):
                    if int(error_code[i]):
                        error_code_flag = True
                        if not (self.auto_retry and self.printer.lookup_object('print_stats').state == 'printing'
                                and self.printer.lookup_object('box', None) and self.printer.lookup_object('box').box_action.Tn_action_flag is False
                                and self.printer.lookup_object('filament_rack', None) and self.printer.lookup_object('filament_rack').remain_material.type):
                            self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(num))))
                        self.printer.send_event('box:handle_motor_extruder_error')
                        logging.info('box:handle_motor_extruder_error start')
                if error_code_flag: self.motor_error_code[str(num)].append(error_code)
            if '1' in warning_code and warning_code not in self.motor_warning_code[str(num)]:
                for i in range(len(warning_code)):
                    if int(warning_code[i]):
                        warning_code_flag = True
                        self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(num))))
                if warning_code_flag: self.motor_warning_code[str(num)].append(warning_code)

    def extruder_motor_err_clear(self):
        logging.info('motor_control extruder_motor_err_clear start')
        if not self.is_ready:
            return
        print_stats = self.printer.lookup_object('print_stats')
        logging.info('motor_control print_stats.state:%s' % print_stats.state)
        if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').pause_start == False:
            logging.info('motor_control start PAUSE...')
            self.gcode.run_script_from_command('PAUSE')
            logging.info('motor_control PAUSE END')
            self.gcode.run_script_from_command('M400')
            logging.info('motor_control end PAUSE...')
        self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
        self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
        logging.info('motor_control extruder_motor_err_clear end')

    def extruder_motor_retry(self, eventtime):
        self.wait_auto_retry_end = True
        self.auto_retry = False
        box = self.printer.lookup_object('box', None)
        if box:
            logging.info('start box.flush_material')
            self.gcode.run_script('MOTOR_EXTRUDER_RETRY_PROCESS')

    def _button_handler_x(self, eventtime, state):
        if state and self.is_ready and not self.is_homing:
            self.check_protection_code(MOTOR_NUM[0])

    def _button_handler_y(self, eventtime, state):
        if state and self.is_ready and not self.is_homing:
            self.check_protection_code(MOTOR_NUM[1])

    def _button_handler_z(self, eventtime, state):
        if state and self.is_ready:
            self.check_protection_code(MOTOR_NUM[2])

    def _button_handler_z1(self, eventtime, state):
        if state and self.is_ready:
            self.check_protection_code(MOTOR_NUM[3])

    def _button_handler_e(self, eventtime, state):
        self.gcode.respond_info('extruder stall state:%s' % state)
        if state and self.is_ready:
            self.gcode.respond_info('send_event motor_control:extruder_motor_err_state')
            self.printer.send_event('motor_control:extruder_motor_err_state')
        elif not state and self.is_ready:
            self.gcode.respond_info('send_event motor_control:extruder_motor_err_clear')
            if not self.is_ready:
                return
            if (self.auto_retry and self.printer.lookup_object('print_stats').state == 'printing'
                    and self.printer.lookup_object('box', None) and self.printer.lookup_object('box').box_action.Tn_action_flag is False
                    and self.printer.lookup_object('filament_rack', None) and self.printer.lookup_object('filament_rack').remain_material.type):
                self.gcode.respond_info('send_event motor_control:extruder_motor_retry')
                self.reactor.register_callback(self.extruder_motor_retry)
                return
            while self.wait_auto_retry_end:
                if self.printer.is_shutdown():
                    break
                self.reactor.pause(self.reactor.monotonic() + 0.2)
            self.printer.send_event('motor_control:extruder_motor_err_clear')

    def check_protection_code(self, cur_obj, is_extruder=False):
        print_stats = self.printer.lookup_object('print_stats')
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        if is_extruder:
            self.gcode.respond_info('motor_e 81 check_protection_code')
        else:
            self.gcode.respond_info('motor_%s 8%s check_protection_code' % (motor_model.get(str(cur_obj)), cur_obj))
        if self.is_check_cut_pos_start == True:
            self.cut_state = True
            return
        data = 11
        cmd = Motor_cmd.get('protection')
        data_byte = self.parse.parse_num_to_byte(data)
        error_code_flag = False
        num = cur_obj
        addr = Motor_Addr.get(str(cur_obj))
        def get_gcmd(num, data, extruder=False):
            if extruder:
                return self.gcode.create_gcode_command('MOTOR_CONTROL', 'MOTOR_CONTROL', {'NUM': num, 'DATA': data, 'EXTRUDER': True})
            return self.gcode.create_gcode_command('MOTOR_CONTROL', 'MOTOR_CONTROL', {'NUM': num, 'DATA': data})
        if str(cur_obj) == '5':
            addr = self.bytes_to_int(Motor_Addr.get('1'))
            cmd = self.bytes_to_int(Motor_cmd.get('protection'))
            data = self.bytes_to_int(data_byte, is_data_obj=True)
            data_send = self.data_pack(addr, cmd, data)
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            result = params.get('read')[:-1]
        else:
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
        if result:
            motor_status = result[5:result[2] - 3 + 5]
            binary_str = ''
            for byte_obj in motor_status:
                binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
            error_code = binary_str[0:32]
            warning_code = binary_str[32:]
            warning_code_flag = False
            if '1' in error_code and error_code not in self.motor_error_code[str(cur_obj)]:
                for i in range(len(error_code)):
                    if int(error_code[i]):
                        error_code_flag = True
                        self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(cur_obj))))
                        if is_extruder:
                            self.printer.send_event('box:handle_motor_extruder_error')
                            logging.info('box:handle_motor_extruder_error start')
                self.motor_error_code[str(cur_obj)].append(error_code) if error_code_flag else None
            if '1' in warning_code and warning_code not in self.motor_warning_code[str(cur_obj)]:
                for i in range(len(warning_code)):
                    if int(warning_code[i]):
                        warning_code_flag = True
                        self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(cur_obj))))
                self.motor_warning_code[str(cur_obj)].append(warning_code) if warning_code_flag else None
            if error_code_flag and not is_extruder:
                logging.info('motor_control disable start')
                self.motor_control(get_gcmd(1, 1))
                self.motor_control(get_gcmd(2, 1))
                self.motor_control(get_gcmd(3, 1))
                self.motor_control(get_gcmd(4, 1))
                try:
                    self.motor_control(get_gcmd(1, 1, extruder=True))
                except Exception as err:
                    logging.exception(err)
                logging.info('motor_control disable end')
                toolhead = self.printer.lookup_object('toolhead')
                toolhead._handle_shutdown()
                self.reactor.pause(self.reactor.monotonic() + 0.2)
                toolhead.can_pause = True
                self.force_stop()
                if cur_obj in MOTOR_NUM[2:]:
                    self.gcode.respond_info('run ZDOWN_FORCE_STOP')
                    gcmd = self.printer.lookup_object('gcode').create_gcode_command('ZDOWN_FORCE_STOP', 'ZDOWN_FORCE_STOP', {})
                    self.printer.lookup_object('z_align').cmd_ZDOWN_FORCE_STOP(gcmd)
                try:
                    if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').motor_cancel_print_start == False:
                        self.printer.lookup_object('pause_resume').motor_cancel_print_start = True
                        self.gcode.respond_info('check_protection_code start CANCEL_PRINT')
                        self.gcode.run_script_from_command('MOTOR_CANCEL_PRINT')
                        self.gcode.respond_info('check_protection_code end CANCEL_PRINT')
                except Exception as err:
                    logging.exception(err)
                if self.printer.lookup_object('pause_resume').motor_cancel_print_start == False:
                    cmd = 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5'
                    self.gcode.respond_info('check_protection_code start M84')
                    self.gcode.run_script_from_command('M84')
                    self.gcode.run_script_from_command(cmd)
                    self.gcode.run_script_from_command('M84')
                    self.gcode.run_script_from_command('M400')
                    self.gcode.respond_info('check_protection_code end M84')
            elif error_code_flag and is_extruder:
                self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
                self.gcode.respond_info('run SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
                self.gcode.respond_info('run MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
                self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
                self.reactor.pause(self.reactor.monotonic() + 0.2)
                logging.info('motor_control print_stats.state:%s' % print_stats.state)
                if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').pause_start == False:
                    logging.info('motor_control start PAUSE...')
                    self.gcode.run_script_from_command('PAUSE')
                    logging.info('motor_control PAUSE END')
                    self.gcode.run_script_from_command('M400')
                    logging.info('motor_control end PAUSE...')
            if error_code_flag and not is_extruder:
                self.gcode.respond_info('run MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
                self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')

    def get_status(self, eventime):
        return {'motor_ready': self.is_ready,
                'is_homing': self.is_homing,
                'cut': {'state': bool(self.box_action.cut.cut_present),
                        'pos_x': self.box_action.boxcfg.cut_pos_x},
                'dev_uuid': self.dev_uuid}

    def validate_num_params(self, gcmd):
        MOTOR_NUMS = [i for i in range(10)]
        num = None
        try:
            num = gcmd.get_int('NUM', None, minval=0, maxval=10)
            if num is None or num not in MOTOR_NUMS:
                gcmd.respond_info('NUM:%s must be in %s' % (num, str(MOTOR_NUMS)))
                return False
            return True
        except Exception as err:
            logging.exception(err)
            gcmd.respond_info('NUM:%s must be in %s' % (num, str(MOTOR_NUMS)))
            return False

    def validate_data_params(self, gcmd):
        MOTOR_DATAS = [i for i in range(16)]
        try:
            data = gcmd.get_int('DATA', None, minval=0, maxval=15)
            if data is None or data not in MOTOR_DATAS:
                gcmd.respond_info('DATA must be in %s' % str(MOTOR_DATAS))
                return False
            return True
        except Exception as err:
            logging.exception(err)
            gcmd.respond_info('DATA must be in %s' % str(MOTOR_DATAS))
            return False

    def validate_id_params(self, gcmd):
        MOTOR_IDS = [i for i in range(512)]
        try:
            params_id = gcmd.get_int('ID', None, minval=0, maxval=512)
            if params_id is None or params_id not in MOTOR_IDS:
                gcmd.respond_info('ID must be in %s' % str(MOTOR_IDS))
                return False
            return True
        except Exception as err:
            logging.exception(err)
            gcmd.respond_info('ID must be in %s' % str(MOTOR_IDS))
            return False

    def validate_param_type_params(self, gcmd):
        MOTOR_PARAM_TYPE = ['float', 'int16_t', 'int32_t', 'uint16_t', 'uint32_t']
        try:
            param_type = gcmd.get('PARAMS_TYPE', None)
            if param_type is None or param_type not in MOTOR_PARAM_TYPE:
                gcmd.respond_info('PARAMS_TYPE must be in %s' % str(MOTOR_PARAM_TYPE))
                return False
            return True
        except Exception as err:
            logging.exception(err)
            gcmd.respond_info('PARAMS_TYPE must be in %s' % str(MOTOR_PARAM_TYPE))
            return False

    def validate_param(self, gcmd):
        try:
            param_type = gcmd.get('PARAMS', None)
            if param_type is None:
                gcmd.respond_info('PARAMS is None')
                return False
            return True
        except Exception as err:
            logging.exception(err)
            gcmd.respond_info('PARAMS is None')
            return False

    motor_reboot_help = 'MOTOR_REBOOT NUM=1 固件程序重新启动'
    def motor_reboot(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if self.motor_extruder_reboot(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('reboot')
            data = b'\x00'
            self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data, retries_en=False)

    motor_encoder_calibrate_official_help = 'MOTOR_ENCODER_CALIBRATE_OFFICIAL NUM=1 编码器磁场一键校准'
    def motor_encoder_calibrate_official(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if self.motor_extruder_encoder_calibrate_official(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('encoder_calibrate_official')
            data = b'\x00'
            result = self.box_action.motor_send_data(addr, cmd, 60, data=data, retries_en=False)
            if result:
                status = ''
                state = result[5:result[2] - 3 + 5]
                first_byte = state[0]
                if first_byte == 12:
                    status = '校准成功'
                elif first_byte == 0:
                    status = '没有运行校准'
                elif first_byte == 4:
                    status = '正在进行自校准'
                elif first_byte == 8:
                    status = '运行校准失败'
                else:
                    status = '未知的状态返回值'
                self.gcode.respond_info('编码器磁场一键校准 status:%s' % status)

    motor_elec_offset_calibrate_all_help = 'MOTOR_ELEC_OFFSET_CALIBRATE_ALL  4个电机电零位一键校准'
    def motor_elec_offset_calibrate_all(self, gcmd):
        self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=1')
        self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=2')
        self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=3')
        self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=4')

    cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help = 'cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help  E轴电机报错自动重试处理'
    def cmd_MOTOR_EXTRUDER_RETRY_PROCESS(self, gcmd):
        logging.info('hys: MOTOR_EXTRUDER_RETRY_PROCESS start')
        self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
        self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
        self.gcode.run_script_from_command('M400')
        src_temp = self.printer.lookup_object('extruder').heater.target_temp
        src_pos = self.toolhead.get_position()
        self.gcode.respond_info('velocity: %s, accel: %s, speed: %s' % (
            self.printer.lookup_object('gcode_move').speed * 60,
            self.toolhead.get_max_accel(),
            self.printer.lookup_object('gcode_move').speed_factor))
        self.printer.lookup_object('box').box_action.box_save.save_printer_accel(self.printer.lookup_object('gcode_move').speed * 60,
            self.toolhead.get_max_accel(), self.printer.lookup_object('gcode_move').speed_factor)
        toolhead = self.printer.lookup_object('toolhead')
        max_z = toolhead.kin.limits[2][1]
        act_z = toolhead.get_position()[2]
        move_z = 0.0
        if max_z - act_z >= 2.0:
            move_z = 2.0
        elif max_z - act_z >= 1.0:
            move_z = 1.0
        logging.info('hys: max_z = %.2f, act_z = %.2f, move_z = %.2f' % (max_z, act_z, move_z))
        if move_z:
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 Z%.2f F300' % move_z)
            self.gcode.run_script_from_command('G90')
        remain_material = self.printer.lookup_object('filament_rack').remain_material
        temp = self.printer.lookup_object('box').box_action.get_material_target_max_temp(type=remain_material.type)
        speed = self.printer.lookup_object('box').box_action.get_material_max_extrusion_speed(type=remain_material.type)
        velocity = self.printer.lookup_object('box').box_action.boxcfg.Tn_extrude_velocity[0] * 0.8 if speed is None else speed * 60 * 0.8
        self.gcode.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.gcode.run_script_from_command('M104 S%s' % temp)
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E0.01 F60')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('G4 P30000')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E-1 F%.2f' % velocity)
        self.gcode.run_script_from_command('G0 E70 F%.2f' % velocity)
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('BOX_NOZZLE_CLEAN')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command('M104 S%s' % src_temp)
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E0.01 F60')
        self.gcode.run_script_from_command('G90')
        self.gcode.run_script_from_command('G0 X%.2f Y%.2f F9000' % (src_pos[0], src_pos[1]))
        if move_z:
            self.gcode.run_script_from_command('G91')
            self.gcode.run_script_from_command('G0 Z-%s F300' % move_z)
            self.gcode.run_script_from_command('G90')
        self.printer.lookup_object('box').box_action.box_save.restore_printer_accel()
        logging.info('hys: MOTOR_EXTRUDER_RETRY_PROCESS end')
        self.auto_retry = True
        self.wait_auto_retry_end = False

    motor_elec_offset_calibrate_help = 'MOTOR_ELEC_OFFSET_CALIBRATE NUM=1 电零位一键校准'
    def motor_elec_offset_calibrate(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if self.motor_extruder_elec_offset_calibrate(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('elec_offset_calibrate')
            data = b'\x00'
            result = self.box_action.motor_send_data(addr, cmd, 60, data=data, retries_en=False)
            if result:
                status = ''
                state = result[5:result[2] - 3 + 5]
                first_byte = state[0]
                if first_byte == 0:
                    status = '校准失败'
                elif first_byte == 1:
                    status = '校准成功'
                else:
                    status = '未知的状态返回值'
                bytes_2_5 = state[1:5]
                deg = struct.unpack('<f', bytes_2_5)[0]
                bytes_6_9 = state[5:9]
                pulse = struct.unpack('<f', bytes_6_9)[0]
                self.gcode.respond_info('电零位一键校准 status:%s, 校准结果的最大偏差:%s°, 校准结果均值:%spulse' % (status, deg, pulse))

    motor_boot_help = 'MOTOR_BOOT NUM=1 使系统进入boot模式'
    def motor_boot(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if self.motor_extruder_boot(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('boot')
            data = b'\x00'
            self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data, retries_en=False)

    motor_read485_addr_help = 'MOTOR_READ_ADDR NUM=1 读取电机地址'
    def motor_read485_addr(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if gcmd.get('EXTRUDER', ''):
            return self.motor_extruder_read485_addr(gcmd)
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('read485_addr')
            data = b'\x02'
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data, retries_en=False)
            if result:
                motor_addr = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get motor addr:%s' % motor_addr)
                return motor_addr

    motor_set485_addr_help = 'MOTOR_SET_ADDR NUM=1 设置电机地址'
    def motor_set485_addr(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if self.motor_extruder_set485_addr(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('set485_addr')
            data = b'\x01'
            self.box_action.motor_send_data(addr, cmd, 0.05, data=data, retries_en=False)

    motor_control_help = 'MOTOR_CONTROL NUM=1 DATA=4 电机控制使能相关指令'
    def motor_control(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        if self.motor_extruder_control(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        data = gcmd.get_int('DATA', None, minval=1, maxval=12)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('control')
            data_byte = self.parse.parse_num_to_byte(data)
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                if data == 4:
                    en_pin_state = '未知'
                    control_switch_state = '未知'
                    pwm_state = '未知'
                    if motor_status[0] == 0:
                        en_pin_state = '低'
                    elif motor_status[0] == 1:
                        en_pin_state = '高'
                    if motor_status[1] == 0:
                        control_switch_state = '关闭'
                    elif motor_status[1] == 1:
                        control_switch_state = '开启'
                    if motor_status[2] == 0:
                        pwm_state = '关闭'
                    elif motor_status[2] == 1:
                        pwm_state = '开启'
                    self.gcode.respond_info('电机控制使能状态:%s EN脚电平当前:%s, 控制器当前:%s, pwm输出当前:%s' % (motor_status, en_pin_state, control_switch_state, pwm_state))

    motor_check_protection_after_home_help = 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11 归位后检测4个电机错误码'
    def motor_check_protection_after_home(self, gcmd):
        if not self.validate_data_params(gcmd):
            return
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        data = gcmd.get_int('DATA', None, minval=1, maxval=12)
        cmd = Motor_cmd.get('protection')
        data_byte = self.parse.parse_num_to_byte(data)
        error_code_flag = False
        num = '1'
        for obj in self.motor_closed_loop:
            if obj == 'x':
                num = '1'
            elif obj == 'y':
                num = '2'
            elif obj == 'z':
                num = '3'
            elif obj == 'z1':
                num = '4'
            elif obj == 'e':
                num = '5'
            addr = Motor_Addr.get(num)
            if motor_model[num] == 'e':
                addr = self.bytes_to_int(Motor_Addr.get('1'))
                cmd = self.bytes_to_int(Motor_cmd.get('protection'))
                data = self.bytes_to_int(data_byte, is_data_obj=True)
                data_send = self.data_pack(addr, cmd, data)
                params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
                self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
                result = ''
                if params.get('read'):
                    result = params.get('read')[:-1]
            else:
                result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                binary_str = ''
                for byte_obj in motor_status:
                    binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
                error_code = binary_str[0:32]
                warning_code = binary_str[32:]
                warning_code_flag = False
                if '1' in error_code and error_code not in self.motor_error_code[num]:
                    for i in range(len(error_code)):
                        if int(error_code[i]):
                            error_code_flag = True
                            self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(num)))
                    self.motor_error_code[num].append(error_code) if error_code_flag else None
                if '1' in warning_code and warning_code not in self.motor_warning_code[num]:
                    for i in range(len(warning_code)):
                        if int(warning_code[i]):
                            warning_code_flag = True
                            self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(num)))
                    self.motor_warning_code[num].append(warning_code) if warning_code_flag else None
        if error_code_flag:
            cmd = 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5'
            self.gcode.run_script_from_command('M84')
            self.gcode.run_script_from_command(cmd)
            self.gcode.run_script_from_command('M84')
            self.gcode.respond_info('run_script_from_command M84')
            self.gcode.respond_info('motor_check_protection_after_home MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
            self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')

    motor_auto_check_protection_help = 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11 查询错误码和警告码'
    def motor_auto_check_protection(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        data = gcmd.get_int('DATA', None, minval=1, maxval=12)
        addr = Motor_Addr.get(str(num))
        cmd = Motor_cmd.get('protection')
        retry_times = 3
        while retry_times > 0:
            retry_times -= 1
            data_byte = self.parse.parse_num_to_byte(data)
            if gcmd.get('EXTRUDER', ''):
                addr = self.bytes_to_int(Motor_Addr.get(str(num)))
                cmd = self.bytes_to_int(Motor_cmd.get('protection'))
                data = self.bytes_to_int(data_byte, is_data_obj=True)
                data_send = self.data_pack(addr, cmd, data)
                params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
                self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
                num = 5
                result = ''
                if params.get('read'):
                    result = params.get('read')[:-1]
            else:
                result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                binary_str = ''
                for byte_obj in motor_status:
                    binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
                error_code = binary_str[0:32]
                warning_code = binary_str[32:]
                error_code_flag = False
                warning_code_flag = False
                if '1' in error_code and error_code not in self.motor_error_code[str(num)]:
                    for i in range(len(error_code)):
                        if int(error_code[i]):
                            error_code_flag = True
                            self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(num))))
                    self.motor_error_code[str(num)].append(error_code) if error_code_flag else None
                if '1' in warning_code and warning_code not in self.motor_warning_code[str(num)]:
                    for i in range(len(warning_code)):
                        if int(warning_code[i]):
                            warning_code_flag = True
                            self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(num))))
                    self.motor_warning_code[str(num)].append(warning_code) if warning_code_flag else None
                break

    def motor_extruder_clear_err_warn_code(self):
        num = 1
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('protection'))
        data = self.bytes_to_int(b'\x05', is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        try:
            logging.info('data_send:%s', data_send)
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get recv:%s' % motor_status)
        except Exception as err:
            logging.exception(err)
        return True

    motor_clear_err_warn_code_help = 'MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5 DATA是清除错误码和警告码的参数'
    def motor_clear_err_warn_code(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
        data = gcmd.get_int('DATA', None, minval=1, maxval=10)
        cmd = Motor_cmd.get('protection')
        data_byte = self.parse.parse_num_to_byte(data)
        if num == 0:
            objs = MOTOR_NUM
        else:
            objs = [num]
        num = '1'
        for obj in self.motor_closed_loop:
            if obj == 'x':
                num = '1'
            elif obj == 'y':
                num = '2'
            elif obj == 'z':
                num = '3'
            elif obj == 'z1':
                num = '4'
            elif obj == 'e':
                continue
            addr = Motor_Addr.get(str(num))
            self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
            self.reactor.pause(self.reactor.monotonic() + 0.05)
            self.motor_error_code[str(num)] = []
            self.motor_warning_code[str(num)] = []
        if gcmd.get_int('NUM', 0, minval=0, maxval=10) == 0:
            try:
                self.motor_extruder_clear_err_warn_code()
                self.motor_error_code['5'] = []
                self.motor_warning_code['5'] = []
            except Exception as err:
                logging.error(err)

    motor_get_help = 'MOTOR_GET NUM=1 DATA=1 打印系统所支持变量'
    def motor_get(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        if self.motor_extruder_get(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        data = gcmd.get_int('DATA', None, minval=1, maxval=12)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('get')
            data_byte = self.parse.parse_num_to_byte(data)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                value = ''
                if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
                    value = struct.unpack('<f', motor_status)[0]
                elif data in (11, 12, 13, 14, 15, 16):
                    value = struct.unpack('<I', motor_status)[0]
                self.gcode.respond_info('系统所支持变量当前值%s: result:%s value:%s' % (data_byte, motor_status, value))

    def _motor_flash_param(self, num, data, id_byte, id_params_type, params=None):
        result = None
        if num:
            addr = Motor_Addr.get(MOTOR_NUM_TO_IO_ADDR[num])
            cmd = Motor_cmd.get('flash_param')
            data_byte = self.parse.parse_num_to_byte(data)
            if data == 3 or data == 4:
                data_byte += b'\x00'
            if data == 5 or data == 6:
                data_byte += id_byte
                if data == 5:
                    if id_params_type == 'float':
                        float_bytes = struct.pack('f', float(params))
                        data_byte += float_bytes
                        self.gcode.respond_info('send float_bytes:%s' % float_bytes)
                    elif id_params_type == 'uint16_t':
                        uint16_t_bytes = struct.pack('<H', int(params))
                        data_byte += uint16_t_bytes
                        self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
                    elif id_params_type == 'uint32_t':
                        uint32_t_bytes = struct.pack('>I', int(params))
                        data_byte += uint32_t_bytes
                        self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
                    elif id_params_type == 'int16_t':
                        int16_t_bytes = struct.pack('<h', int(params))
                        data_byte += int16_t_bytes
                        self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
                    elif id_params_type == 'int32_t':
                        int32_t_bytes = struct.pack('>I', int(params))
                        data_byte += int32_t_bytes
                        self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('读取到电机返回值:%s' % str(motor_status))
                if data == 5 and motor_status[0] == 0:
                    self.gcode.respond_info('flash参数操作-写入:%s 失败' % motor_status)
                elif data == 5 and motor_status[0] == 1:
                    self.gcode.respond_info('flash参数操作-写入:%s 成功' % motor_status)
                elif data == 6:
                    if motor_status and len(motor_status) == 1:
                        motor_status = [b'\x00' + motor_status]
                    if motor_status and id_params_type == 'float':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint16_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
                    elif motor_status and id_params_type == 'uint32_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    elif motor_status and id_params_type == 'int16_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
                    elif motor_status and id_params_type == 'int32_t':
                        self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                    else:
                        self.gcode.respond_info('flash参数操作-读取:%s' % motor_status)
        return result

    motor_flash_param_help = 'MOTOR_FLASH_PARAM NUM=1 DATA=1 设置系统flash参数变量的读写'
    def motor_flash_param(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        if gcmd.get('EXTRUDER', ''):
            if getattr(self, 'motor_e_stall', None):
                self.motor_extruder_flash_param(gcmd)
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        data = gcmd.get_int('DATA', None, minval=1, maxval=10)
        param_id = gcmd.get_int('ID', None, minval=0, maxval=65536)
        if param_id is not None:
            id_byte = self.parse.parse_num_to_byte(param_id)
        else:
            id_byte = bytes()
        params = gcmd.get('PARAMS', '')
        id_params_type = gcmd.get('PARAMS_TYPE', 'float')
        self._motor_flash_param(num, data, id_byte, id_params_type, params=params)

    def _motor_sys_param(self, num, data, id_byte=None, id_params_type='float', params=None):
        result = None
        try:
            if num:
                addr = Motor_Addr.get(MOTOR_NUM_TO_IO_ADDR[num])
                cmd = Motor_cmd.get('sys_param')
                data_byte = self.parse.parse_num_to_byte(data)
                if data == 1 or data == 2:
                    data_byte += id_byte
                    if data == 1:
                        if id_params_type == 'float':
                            float_bytes = struct.pack('f', float(params))
                            data_byte += float_bytes
                            self.gcode.respond_info('send float_bytes:%s' % float_bytes)
                        elif id_params_type == 'uint16_t':
                            uint16_t_bytes = struct.pack('<H', int(params))
                            data_byte += uint16_t_bytes
                            self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
                        elif id_params_type == 'uint32_t':
                            uint32_t_bytes = struct.pack('>I', int(params))
                            data_byte += uint32_t_bytes
                            self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
                        elif id_params_type == 'int16_t':
                            int16_t_bytes = struct.pack('<h', int(params))
                            data_byte += int16_t_bytes
                            self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
                        elif id_params_type == 'int32_t':
                            int32_t_bytes = struct.pack('>I', int(params))
                            data_byte += int32_t_bytes
                            self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
                result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
                if result:
                    motor_status = result[5:result[2] - 3 + 5]
                    if data == 1:
                        if not motor_status:
                            self.gcode.respond_info(f'sys参数操作-写入:{motor_status} 失败')
                        write_echo_data = None
                        if motor_status and id_params_type == 'float':
                            if len(motor_status) == 4:
                                write_echo_data = struct.unpack('f', motor_status)[0]
                        elif motor_status and id_params_type == 'uint16_t':
                            if len(motor_status) == 2:
                                write_echo_data = struct.unpack('<H', motor_status)[0]
                        elif motor_status and id_params_type == 'uint32_t':
                            if len(motor_status) == 4:
                                write_echo_data = struct.unpack('>I', motor_status)[0]
                        elif motor_status and id_params_type == 'int16_t':
                            if len(motor_status) == 2:
                                write_echo_data = struct.unpack('<h', motor_status)[0]
                        elif motor_status and id_params_type == 'int32_t':
                            if len(motor_status) == 4:
                                write_echo_data = struct.unpack('>I', motor_status)[0]
                        if write_echo_data is None:
                            self.gcode.respond_info(f'sys参数操作-写入失败:{motor_status}')
                        else:
                            self.gcode.respond_info(f'sys参数操作-写入成功:{id_byte} value:{write_echo_data}')
                    elif data == 2:
                        if motor_status and len(motor_status) == 1:
                            motor_status = [b'\x00' + motor_status]
                        if motor_status and id_params_type == 'float':
                            self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
                        elif motor_status and id_params_type == 'uint16_t':
                            self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
                        elif motor_status and id_params_type == 'uint32_t':
                            self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                        elif motor_status and id_params_type == 'int16_t':
                            self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
                        elif motor_status and id_params_type == 'int32_t':
                            self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
                        else:
                            self.gcode.respond_info('sys参数操作-读取:%s' % motor_status)
                    elif data == 3:
                        if motor_status[0] == 0:
                            self.gcode.respond_info('sys参数操作-更新:%s 失败' % motor_status)
                        if motor_status[0] == 1:
                            self.gcode.respond_info('sys参数操作-更新:%s 成功' % motor_status)
        except Exception as e:
            logging.warning(f'_motor_sys_param error:{e}')
            result = None
        return result

    motor_sys_param_help = 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS=1.4 PARAMS_TYPE=float 设置操作系统参数变量的读写'
    def motor_sys_param(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        try:
            if gcmd.get('EXTRUDER', ''):
                if getattr(self, 'motor_e_stall', None):
                    self.motor_extruder_sys_param(gcmd)
                return
            num = gcmd.get_int('NUM', None, minval=1, maxval=10)
            data = gcmd.get_int('DATA', None, minval=1, maxval=10)
            param_id = gcmd.get_int('ID', None, minval=0, maxval=65536)
            if param_id is not None:
                id_byte = self.parse.parse_num_to_byte(param_id)
            else:
                id_byte = bytes()
            params = gcmd.get('PARAMS', '')
            id_params_type = gcmd.get('PARAMS_TYPE', 'float')
            self._motor_sys_param(num, data, id_byte, id_params_type, params=params)
        except Exception as e:
            logging.warning(e)

    motor_version_help = 'MOTOR_VERSION NUM=1 DATA=0 查询固件版本号'
    def motor_version(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        if self.motor_extruder_version(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        data = gcmd.get_int('DATA', None, minval=0, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('version')
            data_byte = self.parse.parse_num_to_byte(0)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                info = {'fireware_ver': '', 'cmd_system_ver': '', 'protection_ver': '', 'flash_param_ver': '', 'logger_ver': ''}
                motor_status = result[5:result[2] - 3 + 5]
                info['fireware_ver'] = '%s.%s.%s.%s' % (motor_status[0], motor_status[1], motor_status[2], motor_status[3])
                info['cmd_system_ver'] = '%s.%s' % (motor_status[4], motor_status[5])
                info['protection_ver'] = '%s.%s' % (motor_status[6], motor_status[7])
                info['flash_param_ver'] = '%s.%s' % (motor_status[8], motor_status[9])
                info['logger_ver'] = '%s.%s' % (motor_status[10], motor_status[11])
                ret = {}
                if data == 0:
                    ret = info
                elif data == 1:
                    ret['fireware_ver'] = info['fireware_ver']
                elif data == 2:
                    ret['cmd_system_ver'] = info['cmd_system_ver']
                elif data == 3:
                    ret['protection_ver'] = info['protection_ver']
                elif data == 4:
                    ret['flash_param_ver'] = info['flash_param_ver']
                elif data == 5:
                    ret['logger_ver'] = info['logger_ver']
                self.gcode.respond_info('获取版本号数据%s: recv:%s result:%s' % (data_byte, motor_status, str(ret)))

    motort_stall_mode_help = 'MOTOR_STALL_MODE DATA=2 改变stall管脚模式 1限位堵转信号 2紧急保护输出'
    def motort_stall_mode(self, gcmd):
        if not self.validate_data_params(gcmd):
            return
        data = gcmd.get_int('DATA', 2, minval=1, maxval=10)
        if data == 1:
            self.is_homing = True
        cmd = Motor_cmd.get('stall_mode')
        data_byte = self.parse.parse_num_to_byte(data)
        for num in MOTOR_NUM[:2]:
            addr = Motor_Addr.get(str(num))
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('stall mode change motor8%s: send:%s recv:%s' % (num, data_byte, motor_status))
        self.reactor.pause(self.reactor.monotonic() + 0.05)
        if data == 2:
            self.reactor.pause(self.reactor.monotonic() + 0.05)
            self.is_homing = False

    motor_uuid_help = 'MOTOR_VERSION NUM=1 DATA=0 查询固件版本号'
    def motor_uuid(self, gcmd):
        if not self.validate_num_params(gcmd):
            return
        if not self.validate_data_params(gcmd):
            return
        if self.motor_extruder_version(gcmd):
            return
        num = gcmd.get_int('NUM', None, minval=1, maxval=10)
        data = gcmd.get_int('DATA', None, minval=0, maxval=10)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('dev_uuid')
            data_byte = self.parse.parse_num_to_byte(data)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                dev_uuid = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('get dev_uuid: %s', dev_uuid)

    def motor_dev_uuid(self, web_request):
        n = web_request.get('num', None)
        num_list = list(n) if n else \
            MOTOR_NUM
        for num in num_list:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('dev_uuid')
            data_byte = self.parse.parse_num_to_byte(2)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                dev_uuid = result[5:result[2] - 3 + 5]
                fmt = '<8B'
                unpacked = struct.unpack(fmt, dev_uuid)
                self.dev_uuid[MOTOR_NUM_TO_NAME.get(int(num), None)] = unpacked
        logging.info(f'get dev_uuid: {self.dev_uuid}')
        web_request.send({'dev_uuid': self.dev_uuid})

    def motor_err_detail_data(self, web_request):
        num = web_request.get('num', None)
        code = web_request.get('code', 0)
        dev_uuid = web_request.get('dev_uuid', None)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('err_detail_data')
            data_byte = self.parse.parse_num_to_byte(2)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                err_detail_data = result[5:result[2] - 3 + 5]
                fmt = '<I8BfHfiiffffffffi'
                if len(err_detail_data) < struct.calcsize(fmt):
                    raise ValueError(f'数据长度 {len(err_detail_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
                unpacked = struct.unpack(fmt, err_detail_data[:66])
                keys = ['err_code', 'dev_uuid', 'elec_offset', 'phase_order_invert',
                        'elec_offset_err_deg', 'encoder_fdb', 'encoder_fdb_last',
                        'pos_fdb_encoder', 'spd_fdb_encoder', 'spd_fdb_ctrl', 'id', 'iq',
                        'board_detect_power_supply_V', 'board_detect_temperature_C',
                        'pos_loop_pid_err', 'step_increment']
                result = {'unpacked': unpacked[1:9]}
                result.update(dict(zip(keys[0:1] + keys[2:], unpacked[0:1] + unpacked[9:])))
                fmt, fields = ERR_CODE_TO_UNION.get(result.get('err_code'), (None, None))
                if not fmt:
                    return
                size = struct.calcsize(fmt)
                if len(err_detail_data[66:]) < size:
                    raise ValueError(f'union 数据不足: {len(err_detail_data[66:])} < {size}')
                union_values = struct.unpack(fmt, err_detail_data[66:][:size])
                result.update(dict(zip(fields, union_values)))
                for ty in ('pos_data_sample', 'spd_data_sample'):
                    result.update(self._motor_pos_spd_sample_data(num=num, ty=ty))
                result['code'] = code
                self.gcode.respond_info('err_detail_data: %s', str(result))
                web_request.send(result)

    def _motor_pos_spd_sample_data(self, num, ty):
        _value_dict = {}
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get(str(ty))
            data_byte = self.parse.parse_num_to_byte(2)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                fmt = '<' + '<ffff'.lstrip('<>!@=') * int(result[5])
                pos_spd_sample_data = result[6:result[2] - 3 + 5]
                if len(pos_spd_sample_data) < struct.calcsize(fmt):
                    raise ValueError(f'数据长度 {len(pos_spd_sample_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
                unpacked = struct.unpack(fmt, pos_spd_sample_data)
                keys = {'pos_data_sample': ['fdb_pos', 'leso_pos', 'target_pos', 'leso_err'],
                        'spd_data_sample': ['fdb_spd', 'leso_spd', 'target_spd', 'leso_in_u']}
                _value_dict[str(ty)] = [
                    dict(zip(keys.get(str(ty)), unpacked[i:i + 4]))
                    for i in range(0, len(unpacked), 4)]
                return _value_dict

    def motor_cut_detail_data(self, web_request):
        num = web_request.get('num', None)
        code = web_request.get('code', 0)
        dev_uuid = web_request.get('dev_uuid', None)
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('cut_detail_data')
            data_byte = self.parse.parse_num_to_byte(2)
            result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
            if result:
                cut_detail_data = result[5:result[2] - 3 + 5]
                fmt = '<I8BfHfiiffffffffif'
                if len(cut_detail_data) < struct.calcsize(fmt):
                    raise ValueError(f'数据长度 {len(cut_detail_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
                unpacked = struct.unpack(fmt, cut_detail_data[:70])
                keys = ['err_code', 'dev_uuid', 'elec_offset', 'phase_order_invert',
                        'elec_offset_err_deg', 'encoder_fdb', 'encoder_fdb_last',
                        'pos_fdb_encoder', 'spd_fdb_encoder', 'spd_fdb_ctrl', 'id', 'iq',
                        'board_detect_power_supply_V', 'board_detect_temperature_C',
                        'pos_loop_pid_err', 'step_increment',
                        'param_peak_overcurrent_A']
                result = {'unpacked': unpacked[1:9]}
                result.update(dict(zip(keys[0:1] + keys[2:], unpacked[0:1] + unpacked[9:])))
                result.update(self._motor_no_cut_detail_data(num))
                result['code'] = code
                self.gcode.respond_info('cut_detail_data: %s', str(result))
                web_request.send(result)

    def _motor_no_cut_detail_data(self, num):
        _value_dict = {}
        if num:
            addr = Motor_Addr.get(str(num))
            cmd = Motor_cmd.get('get')
            for key, data in NO_ERR_CODE_TO_GET.items():
                data_byte = self.parse.parse_num_to_byte(data)
                result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
                if result:
                    motor_status = result[5:result[2] - 3 + 5]
                    value = ''
                    if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
                        value = struct.unpack('<f', motor_status)[0]
                    elif data in (11, 12, 13, 14, 15, 16):
                        value = struct.unpack('<I', motor_status)[0]
                    _value_dict[key] = value
            return _value_dict

    motor_check_cut_pos_help = 'MOTOR_CHECK_CUT_POS 通过x电机 tall引脚电流定位切刀位置'
    def motor_check_cut_pos(self, gcmd):
        if 'xy' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
            self.gcode.run_script_from_command('G28 X Y')
            self.gcode.run_script_from_command('BED_MESH_CLEAR')
        self.reactor.pause(self.reactor.monotonic() + 1.)
        gcode_move = self.printer.lookup_object('gcode_move')
        self.is_check_cut_pos_start = True  # stock: an exception below leaves motor errors ignored until restart
        cmd = Motor_cmd.get('stall_mode')
        addr = Motor_Addr.get(str(MOTOR_NUM[0]))
        data_byte = self.parse.parse_num_to_byte(4)
        result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
        old_motor_mode = result[5:result[2] - 3 + 4]
        self.gcode.respond_info('get_stall_mode motor_9:%s  ' % old_motor_mode)
        data_byte = self.parse.parse_num_to_byte(3)
        addr = Motor_Addr.get(str(MOTOR_NUM[0]))
        result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
        if result:
            motor_status = result[5:result[2] - 3 + 5]
            self.gcode.respond_info('set_stall_mode motor_8:%s: send:%s recv:%s' % (MOTOR_NUM[0], data_byte, motor_status))
        else:
            self.gcode.respond_info('set_stall_mode_faild motor_8:%s: send:%s recv:None' % (MOTOR_NUM[0], data_byte))
            self.is_check_cut_pos_start = False
            return
        if self.box_action.filament_switch_sensor.runout_helper.filament_present:
            self.gcode.respond_raw(key_cut_filament_err)
            addr = Motor_Addr.get(str(MOTOR_NUM[0]))
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=old_motor_mode, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('set_stall_mode motor_10:%s: send:%s recv:%s' % (MOTOR_NUM[0], old_motor_mode, motor_status))
            self.is_check_cut_pos_start = False
            raise gcmd.error(key_cut_filament_err)
        if not self.box_action.cut.state():
            self.gcode.respond_raw(key_cutter_not_exist)
            addr = Motor_Addr.get(str(MOTOR_NUM[0]))
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=old_motor_mode, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                self.gcode.respond_info('set_stall_mode motor_10:%s: send:%s recv:%s' % (MOTOR_NUM[0], old_motor_mode, motor_status))
            self.is_check_cut_pos_start = False
            raise gcmd.error(key_cutter_not_exist)
        max_accel = self.toolhead.get_max_accel()
        max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000')
        pre_cut_cal_pos_x = self.printer.lookup_object('box').box_action.boxcfg.pre_cut_cal_pos_x
        check_cut_pos_x_max = self.printer.lookup_object('box').box_action.boxcfg.check_cut_pos_x_max
        check_cut_pos_x_min = self.printer.lookup_object('box').box_action.boxcfg.check_cut_pos_x_min
        pre_cut_pos_y = self.printer.lookup_object('box').box_action.boxcfg.pre_cut_pos_y
        spd_8k = 133.33333333333334
        spd_5k = 83.33333333333333
        self.toolhead.manual_move([None, pre_cut_pos_y, None, None], spd_8k)
        self.toolhead.manual_move([pre_cut_cal_pos_x, None, None, None], spd_5k)
        self.toolhead.wait_moves()
        self.cut_state = False
        spd_6k = 100.0
        count = 99
        while count > 0:
            target_x = pre_cut_cal_pos_x + 0.1 * (count - 100)
            self.toolhead.manual_move([target_x, None, None, None], spd_6k)
            self.toolhead.wait_moves()
            if self.cut_state:
                x = gcode_move.last_position[0]
                self.toolhead.manual_move([200., None, None, None], spd_6k)
                self.toolhead.wait_moves()
                get_cut_pos_x = x + self.cut_pos_offset
                self.gcode.respond_info('last cut_pos:%s' % self.box_action.boxcfg.cut_pos_x)
                self.gcode.respond_info(
                    'final pos:%s x:%s cut_pos_offset:%s cut_pos:%s+%s=%s'
                    % (str(gcode_move.last_position), x, self.cut_pos_offset, x,
                       self.cut_pos_offset, get_cut_pos_x))
                if get_cut_pos_x > check_cut_pos_x_max or \
                        get_cut_pos_x < check_cut_pos_x_min:
                    self.gcode.respond_raw(key_cut_pos_err % (
                        check_cut_pos_x_max, check_cut_pos_x_min, get_cut_pos_x))
                    logging.warning(key_cut_pos_err % (
                        check_cut_pos_x_max, check_cut_pos_x_min, get_cut_pos_x))
                self.box_action.boxcfg.cut_pos_x = get_cut_pos_x
                configfile = self.printer.lookup_object('configfile')
                configfile.set('box', 'cut_pos_x', '%.2f' % self.box_action.boxcfg.cut_pos_x)
                self.gcode.run_script_from_command('CXSAVE_CONFIG')
                break
            self.toolhead.manual_move([50., None, None, None], spd_6k)
            self.toolhead.wait_moves()
            count -= 1
        data_byte = self.parse.parse_num_to_byte(2)
        addr = Motor_Addr.get(str(MOTOR_NUM[0]))
        result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
        if result:
            motor_status = result[5:result[2] - 3 + 5]
            self.gcode.respond_info('set_stall_mode motor_8%s: send:%s recv:%s' % (MOTOR_NUM[0], data_byte, motor_status))
        self.cut_state = False
        self.is_check_cut_pos_start = False
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel, max_accel_to_decel))
        self.printer.send_event('v_sd:reset_cut_calibration_count')

    def check_motor_pin_io(self):
        toolhead = self.printer.lookup_object('toolhead')
        oid = toolhead.kin.rails[2].steppers[0]._oid
        cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
                                                       'gpio_status oid=%c status=%c',
                                                       oid=oid)

        def resend_set_io(obj_info, dir_step_obj, value):
            n = 3
            pin = obj_info[0]
            if pin.startswith('!'):
                pin = pin[1:]
            while n > 0:
                n -= 1
                toolhead.register_lookahead_callback(lambda print_time: dir_step_obj.set_digital(print_time, int(value)))
                self.gcode.run_script_from_command('M400')
                self.reactor.pause(self.reactor.monotonic() + 0.2)
                result = cmd_query_gpio.send([oid, pin])
                if result.get('status', -1) != int(value):
                    if obj_info[0].startswith('!'):
                        logging.info('pin:%s value:%s resend success result:%s' % (pin, value, str(result)))
                        return
                    logging.info('pin:%s value:%s resend fail result:%s' % (pin, value, str(result)))
                else:
                    logging.info('pin:%s value:%s resend success result:%s' % (pin, value, str(result)))
                    return
            self.gcode._respond_error('{"code":"key799", "msg":"Motor set pin init io status error", "values":["%s:%s"]}' % (pin, value))
            self.reactor.pause(self.reactor.monotonic() + 5.0)
            raise

        objs_info = []
        objs = []
        for obj in self.motor_closed_loop:
            if obj == 'x':
                objs += [self.motor_x_dir, self.motor_x_step]
                objs_info += [self.motor_x_dir_info, self.motor_x_step_info]
            elif obj == 'y':
                objs += [self.motor_y_dir, self.motor_y_step]
                objs_info += [self.motor_y_dir_info, self.motor_y_step_info]
            elif obj == 'z':
                objs += [self.motor_z_dir, self.motor_z_step]
                objs_info += [self.motor_z_dir_info, self.motor_z_step_info]
            elif obj == 'z1':
                objs += [self.motor_z1_dir, self.motor_z1_step]
                objs_info += [self.motor_z1_dir_info, self.motor_z1_step_info]
        for index, obj_info in enumerate(objs_info):
            pin_obj = obj_info[0]
            if pin_obj.startswith('!'):
                pin_obj = pin_obj[1:]
            result = cmd_query_gpio.send([oid, pin_obj])
            if result.get('status', -1) != int(obj_info[1]):
                if obj_info[0].startswith('!'):
                    logging.info('pin:%s value:%s success result:%s' % (obj_info[0], obj_info[1], str(result)))
                else:
                    logging.info('pin:%s value:%s fail result:%s' % (obj_info[0], obj_info[1], str(result)))
                    logging.info('resend pin:%s value:%s' % (obj_info[0], obj_info[1]))
                    resend_set_io(obj_info, objs[index], int(obj_info[1]))
            else:
                logging.info('pin:%s value:%s success result:%s' % (obj_info[0], obj_info[1], str(result)))

    def check_motor_pin_io_restore(self):
        toolhead = self.printer.lookup_object('toolhead')
        oid = toolhead.kin.rails[2].steppers[0]._oid
        cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
                                                       'gpio_status oid=%c status=%c',
                                                       oid=oid)

        def resend_set_io(obj_info, dir_step_obj, value):
            n = 3
            pin = obj_info[0]
            if pin.startswith('!'):
                pin = pin[1:]
            while n > 0:
                n -= 1
                toolhead.register_lookahead_callback(lambda print_time: dir_step_obj.set_digital(print_time, int(value)))
                self.gcode.run_script_from_command('M400')
                self.reactor.pause(self.reactor.monotonic() + 0.2)
                result = cmd_query_gpio.send([oid, pin])
                if result.get('status', -1) != int(value):
                    if obj_info[0].startswith('!'):
                        logging.info('pin:%s value:%s resend success result:%s' % (pin, value, str(result)))
                        return
                    logging.info('pin:%s value:%s resend fail result:%s' % (pin, value, str(result)))
                else:
                    logging.info('pin:%s value:%s resend success result:%s' % (pin, value, str(result)))
                    return
            self.gcode._respond_error('{"code":"key800", "msg":"Motor set pin restore io status error", "values":["%s:%s"]}' % (pin, value))
            self.reactor.pause(self.reactor.monotonic() + 5.0)
            raise

        objs_info = []
        objs = []
        for obj in self.motor_closed_loop:
            if obj == 'x':
                objs += [self.motor_x_dir, self.motor_x_step]
                objs_info += [self.motor_x_dir_info, self.motor_x_step_info]
            elif obj == 'y':
                objs += [self.motor_y_dir, self.motor_y_step]
                objs_info += [self.motor_y_dir_info, self.motor_y_step_info]
            elif obj == 'z':
                objs += [self.motor_z_dir, self.motor_z_step]
                objs_info += [self.motor_z_dir_info, self.motor_z_step_info]
            elif obj == 'z1':
                objs += [self.motor_z1_dir, self.motor_z1_step]
                objs_info += [self.motor_z1_dir_info, self.motor_z1_step_info]
        for index, obj_info in enumerate(objs_info):
            pin_obj = obj_info[0]
            if pin_obj.startswith('!'):
                pin_obj = pin_obj[1:]
            value = 1 if obj_info[0].startswith('!') else 0
            result = cmd_query_gpio.send([oid, pin_obj])
            if result.get('status', -1) != 0:
                if obj_info[0].startswith('!'):
                    logging.info('pin:%s value:%s success result:%s' % (obj_info[0], value, str(result)))
                else:
                    logging.info('pin:%s value:%s fail result:%s' % (obj_info[0], value, str(result)))
                    logging.info('resend pin:%s value:%s' % (obj_info[0], value))
                    resend_set_io(obj_info, objs[index], value)
            else:
                logging.info('pin:%s value:%s success result:%s' % (obj_info[0], value, str(result)))

    motor_read_all_pin_io_status_help = 'MOTOR_READ_ALL_PIN_IO 获取4个电机dir和step引脚IO状态'
    def motor_read_all_pin_io_status(self, gcmd):
        toolhead = self.printer.lookup_object('toolhead')
        oid = toolhead.kin.rails[2].steppers[0]._oid
        cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
                                                       'gpio_status oid=%c status=%c',
                                                       oid=oid)
        objs_info = [self.motor_x_dir_info, self.motor_x_step_info, self.motor_y_dir_info, self.motor_y_step_info,
                     self.motor_z_dir_info, self.motor_z_step_info, self.motor_z1_dir_info, self.motor_z1_step_info]
        for index, obj_info in enumerate(objs_info):
            pin_obj = obj_info[0]
            if obj_info[0] == '!PB7':
                pin_obj = 'PB7'
            result = cmd_query_gpio.send([oid, pin_obj])
            self.gcode.respond_info('get pin:%s status:%s' % (obj_info[0], str(result)))

    def set_motor_pin_dir(self, toolhead):
        for obj in self.motor_closed_loop:
            if obj == 'x':
                toolhead.register_lookahead_callback(lambda print_time: self.motor_x_dir.set_digital(print_time, int(self.motor_x_dir_info[1])))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_x_step.set_digital(print_time, int(self.motor_x_step_info[1])))
            elif obj == 'y':
                toolhead.register_lookahead_callback(lambda print_time: self.motor_y_dir.set_digital(print_time, int(self.motor_y_dir_info[1])))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_y_step.set_digital(print_time, int(self.motor_y_step_info[1])))
            elif obj == 'z':
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z_dir.set_digital(print_time, int(self.motor_z_dir_info[1])))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z_step.set_digital(print_time, int(self.motor_z_step_info[1])))
            elif obj == 'z1':
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z1_dir.set_digital(print_time, int(self.motor_z1_dir_info[1])))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z1_step.set_digital(print_time, int(self.motor_z1_step_info[1])))

    def set_motor_pin_normal(self, toolhead):
        for obj in self.motor_closed_loop:
            if obj == 'x':
                x_dir_value = 1 if self.motor_x_dir_info[0].startswith('!') and int(self.motor_x_dir_info[1]) == 0 else 0
                x_step_value = 1 if self.motor_x_step_info[0].startswith('!') and int(self.motor_x_step_info[1]) == 0 else 0
                toolhead.register_lookahead_callback(lambda print_time: self.motor_x_dir.set_digital(print_time, x_dir_value))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_x_step.set_digital(print_time, x_step_value))
            elif obj == 'y':
                y_dir_value = 1 if self.motor_y_dir_info[0].startswith('!') and int(self.motor_y_dir_info[1]) == 0 else 0
                y_step_value = 1 if self.motor_y_step_info[0].startswith('!') and int(self.motor_y_step_info[1]) == 0 else 0
                toolhead.register_lookahead_callback(lambda print_time: self.motor_y_dir.set_digital(print_time, y_dir_value))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_y_step.set_digital(print_time, y_step_value))
            elif obj == 'z':
                z_dir_value = 1 if self.motor_z_dir_info[0].startswith('!') and int(self.motor_z_dir_info[1]) == 0 else 0
                z_step_value = 1 if self.motor_z_step_info[0].startswith('!') and int(self.motor_z_step_info[1]) == 0 else 0
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z_dir.set_digital(print_time, z_dir_value))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z_step.set_digital(print_time, z_step_value))
            elif obj == 'z1':
                z1_dir_value = 1 if self.motor_z1_dir_info[0].startswith('!') and int(self.motor_z1_dir_info[1]) == 0 else 0
                z1_step_value = 1 if self.motor_z1_step_info[0].startswith('!') and int(self.motor_z1_step_info[1]) == 0 else 0
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z1_dir.set_digital(print_time, z1_dir_value))
                toolhead.register_lookahead_callback(lambda print_time: self.motor_z1_step.set_digital(print_time, z1_step_value))

    def set_z_stall_mode(self):
        cmd = Motor_cmd.get('stall_mode')
        for obj in self.motor_closed_loop:
            motor_addr_num = 0
            if obj == 'z':
                motor_addr_num = 3
            elif obj == 'z1':
                motor_addr_num = 4
            else:
                continue
            count = 3
            while count > 0:
                addr = Motor_Addr.get(str(motor_addr_num))
                result = self.box_action.motor_send_data(addr, cmd, 0.05, data=self.parse.parse_num_to_byte(2), retries_en=False)
                if result:
                    motor_status = result[5:result[2] - 3 + 5]
                    if motor_status == b'\x02':
                        logging.info('stall mode change motor8%s: send:%s recv:%s' % (motor_addr_num, self.parse.parse_num_to_byte(2), motor_status))
                        break
                self.reactor.pause(self.reactor.monotonic() + 0.05)
                count -= 1
            if count == 0:
                self.gcode._respond_error('{"code":"key801", "msg":"Motor %s set_z_stall_mode failed, exceeding maximum retry count", "values":["z"]}' % motor_addr_num)
                self.reactor.pause(self.reactor.monotonic() + 5.0)
                raise

    def set_e_stall_mode(self):
        data_byte = self.parse.parse_num_to_byte(2)
        addr = self.bytes_to_int(Motor_Addr.get('1'))
        cmd = self.bytes_to_int(Motor_cmd.get('stall_mode'))
        data = self.bytes_to_int(data_byte, is_data_obj=True)
        data_send = self.data_pack(addr, cmd, data)
        count = 3
        while count > 0:
            params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
            self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
            result = ''
            if params.get('read'):
                result = params.get('read')[:-1]
                motor_status = result[5:result[2] - 3 + 5]
                if motor_status == b'\x02':
                    logging.info('stall mode change motor_e: send:%s recv:%s' % (data_byte, motor_status))
                    break
            count -= 1
            if count == 0:
                self.gcode._respond_error('{"code":"key802", "msg":"Motor e set_e_stall_mode failed, exceeding maximum retry count", "values":["e"]}')

    def motor_config_params_init(self):
        MOTOR_MAP = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 1}
        try:
            from extras.motor_params_config import objs
        except:
            objs = {}
        for obj in self.motor_closed_loop:
            params_init_data = {}
            for option in objs.get(obj):
                params = objs.get(obj).get(option)
                if len(params) == 3:
                    params_init_data.update({int(params[0]): [params[1], float(params[2]) if params[1] == 'float' else int(params[2])]})
            for key in params_init_data:
                value = params_init_data.get(key)
                extruder_flag = False if obj != 'e' else True
                self.check_and_retry(MOTOR_MAP[obj], 1, key, value[1], value[0], extruder=extruder_flag)
            self.reactor.pause(self.reactor.monotonic() + 0.001)

    def check_and_retry(self, num, data, id, params, id_params_type, extruder=False):
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        connect_fail_obj = motor_model.get(str(num))
        count = 3
        while count > 0:
            msg = 'e motor ' if extruder == True else '%s motor ' % connect_fail_obj
            if extruder == True:
                result_value = self.motor_extruder_sys_param_init(num, data, id, params, id_params_type)
            else:
                result_value = self.motor_sys_param_init(num, data, id, params, id_params_type)
            if result_value is not None:
                if id_params_type == 'float' and round(params, 7) == round(result_value, 7):
                    return
                if result_value == params:
                    return
                msg += 'ID:%s setting failed, target value:%s and read return result value:%s are not equal' % (id, params, result_value)
                self.gcode._respond_error(msg)
            else:
                msg += 'ID:%s setting failed, Read null value, resending parameters for re verification' % id
                self.gcode._respond_error(msg)
            count -= 1
        if extruder == True:
            connect_fail_obj = 'e'
        if count == 0:
            self.gcode._respond_error('{"code":"key803", "msg":"%s motor parameter ID:%s setting failed, exceeding the maximum retry count", "values":["%s"]}' % (connect_fail_obj, id, connect_fail_obj))
            self.reactor.pause(self.reactor.monotonic() + 5.0)
            raise

    def motor_sys_param_init(self, num, data, id, params, id_params_type):
        addr = Motor_Addr.get(str(num))
        cmd = Motor_cmd.get('sys_param')
        data_byte = self.parse.parse_num_to_byte(data)
        if data == 3:
            result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                if motor_status[0] == 0:
                    self.gcode.respond_info('motor_sys_param update:%s fail' % motor_status)
                if motor_status[0] == 1:
                    self.gcode.respond_info('motor_sys_param update:%s success' % motor_status)
        else:
            id_byte = self.parse.parse_num_to_byte(id)
            data_byte += id_byte
            if id_params_type == 'float':
                float_bytes = struct.pack('f', float(params))
                data_byte += float_bytes
            elif id_params_type == 'uint16_t':
                uint16_t_bytes = struct.pack('<H', int(params))
                data_byte += uint16_t_bytes
            elif id_params_type == 'uint32_t':
                uint32_t_bytes = struct.pack('>I', int(params))
                data_byte += uint32_t_bytes
            elif id_params_type == 'int16_t':
                int16_t_bytes = struct.pack('<h', int(params))
                data_byte += int16_t_bytes
            elif id_params_type == 'int32_t':
                int32_t_bytes = struct.pack('>I', int(params))
                data_byte += int32_t_bytes
            result = self.box_action.motor_send_data(addr, cmd, 2, data=data_byte, retries_en=False)
            value = self.result_to_value(result, id_params_type)
            return value

    def motor_extruder_sys_param_init(self, num, data, id, params, id_params_type):
        addr = self.bytes_to_int(Motor_Addr.get(str(num)))
        cmd = self.bytes_to_int(Motor_cmd.get('sys_param'))
        data_list = []
        data_list.append(data)
        if data == 3:
            result = None
            data_send = self.data_pack(addr, cmd, self.bytes_to_int(b'\x03', is_data_obj=True))
            recv = self.cmd_transparent_send.send([self.oid, data_send, 50])
            if recv.get('read'):
                result = recv.get('read')[:-1]
            self.gcode.respond_info('e data_send:%s recv_result:%s' % (str(data_send), str(result)))
            if result:
                motor_status = result[5:result[2] - 3 + 5]
                if motor_status[0] == 0:
                    self.gcode.respond_info('motor_sys_param update:%s fail' % motor_status)
                if motor_status[0] == 1:
                    self.gcode.respond_info('motor_sys_param update:%s success' % motor_status)
        else:
            if id > -1:
                data_list.append(id)
            if id_params_type == 'float':
                data_list.append(float(params))
            elif id_params_type == 'uint16_t':
                data_list.append(int(params))
            elif id_params_type == 'uint32_t':
                data_list.append(int(params))
            elif id_params_type == 'int16_t':
                data_list.append(int(params))
            elif id_params_type == 'int32_t':
                data_list.append(int(params))
            data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
            timeout = 2000
            recv = self.cmd_transparent_send.send([self.oid, data_send, timeout])
            result = None
            if recv.get('read'):
                result = recv.get('read')[:-1]
            self.gcode.respond_info('e data_send:%s recv_result:%s' % (str(data_send), str(result)))
            value = self.result_to_value(result, id_params_type)
            return value

    def result_to_value(self, result, id_params_type):
        if not result:
            return None
        value = None
        try:
            motor_status = result[5:result[2] - 3 + 5]
            if motor_status and len(motor_status) == 1:
                motor_status = [b'\x00' + motor_status]
            if motor_status and id_params_type == 'float':
                value = struct.unpack('f', motor_status)[0]
            elif motor_status and id_params_type == 'uint16_t':
                value = struct.unpack('<H', motor_status)[0]
            elif motor_status and id_params_type == 'uint32_t':
                value = struct.unpack('>I', motor_status)[0]
            elif motor_status and id_params_type == 'int16_t':
                value = struct.unpack('<h', motor_status)[0]
            elif motor_status and id_params_type == 'int32_t':
                value = struct.unpack('>I', motor_status)[0]
        except Exception as err:
            logging.error('result:%s err:%s' % (str(result), str(err)))
            logging.exception(err)
        return value

    def set_motor_pin(self):  # stock: a move while this runs can leave a motor's direction inverted
        self.cmd_transparent_send = self.nozzle_mcu.lookup_query_command(
            'transparent_send oid=%c write=%*s timeout_ms=%u', 'transparent_response oid=%c read=%*s',
            oid=self.oid, cq=None, extruder_transparent=True)
        count = 1
        toolhead = self.printer.lookup_object('toolhead')
        self.set_motor_pin_dir(toolhead)
        self.gcode.run_script_from_command('M400')
        self.check_motor_pin_io()
        self.gcode.respond_info('initial set_pin_io done')
        connect_fail_objs = []
        motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
        MOTOR_MAP = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 1}
        try:
            if self.switch == 0:
                for i in range(3):
                    self.set_motor_pin_normal(toolhead)
                    self.reactor.pause(self.reactor.monotonic() + 0.1)
                self.gcode.respond_info('switch=0 set_pin_io 0')
                self.gcode.run_script_from_command('M400')
                return
            self.reactor.pause(self.reactor.monotonic() + 0.2)
            while count <= self.retries:
                connect_fail_objs = []
                motor_set_addr_gcmd = self.gcode.create_gcode_command('MOTOR_SET_ADDR', 'MOTOR_SET_ADDR', {'NUM': 9})
                motor_extruder_set_addr_gcmd = self.gcode.create_gcode_command('MOTOR_SET_ADDR', 'MOTOR_SET_ADDR', {'NUM': 9, 'EXTRUDER': True})
                self.motor_set485_addr(motor_set_addr_gcmd)
                self.motor_set485_addr(motor_extruder_set_addr_gcmd)
                self.gcode.respond_info('broadcast retries:%s' % count)
                self.reactor.pause(self.reactor.monotonic() + 0.1)
                num = 0
                for obj in self.motor_closed_loop:
                    if obj == 'e':
                        if self.motor_read485_addr(self.gcode.create_gcode_command('MOTOR_READ_ADDR', 'MOTOR_READ_ADDR', {'NUM': 1, 'EXTRUDER': True})):
                            num += 1
                        elif 'e' not in connect_fail_objs:
                            connect_fail_objs.append('e')
                    else:
                        motor_addr_num = MOTOR_MAP.get(obj, 0)
                        self.reactor.pause(self.reactor.monotonic() + 0.05)
                        if self.motor_read485_addr(self.gcode.create_gcode_command('MOTOR_READ_ADDR', 'MOTOR_READ_ADDR', {'NUM': motor_addr_num})):
                            num += 1
                        elif motor_model.get(str(motor_addr_num)) not in connect_fail_objs:
                            connect_fail_objs.append(motor_model.get(str(motor_addr_num)))
                if num == len(self.motor_closed_loop):
                    connect_fail_objs = []
                    self.motor_params_init = True
                    self.gcode.respond_info('All motors are normal')
                    self.set_z_stall_mode()
                    if 'e' in self.motor_closed_loop:
                        self.set_e_stall_mode()
                    self.gcode.run_script_from_command('MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11')
                    self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
                    break
                self.reactor.pause(self.reactor.monotonic() + 1.0)
                count += 1
        except Exception as err:
            logging.error(err)
        for i in range(3):
            self.set_motor_pin_normal(toolhead)
            self.reactor.pause(self.reactor.monotonic() + 0.1)
        self.gcode.run_script_from_command('M400')
        self.check_motor_pin_io_restore()
        self.gcode.respond_info('restore set_pin_io done')
        self.reactor.pause(self.reactor.monotonic() + 1.0)
        try:
            from extras.motor_params_config import objs
            for obj in self.motor_closed_loop:
                objs.get(obj, None)
        except Exception as err:
            pass
        if count != self.retries + 1:
            pass
        self.verify_sys_param()
        self.is_ready = True
        self.printer.send_event('auto_addr:start')
        if count == self.retries + 1:
            self.is_ready = False
            msg = '{"code":"key798", "msg":"Motor connection failed, exceeding maximum retry count", "values":%s}' % connect_fail_objs
            self.gcode._respond_error(msg)
            self.reactor.pause(self.reactor.monotonic() + 5.0)
            self.printer.invoke_shutdown(msg)
            raise self.printer.command_error(msg)

    @staticmethod
    def stats_query_string(name):
        def decorator(func):
            def wrapper(self, *args, **kwargs):
                func(self, *args, **kwargs)
                return f'{name}={self._stats_motor_get_value!r} '
            return wrapper
        return decorator

    def _run_script_stats(self, name, key):
        @self.stats_query_string(name)
        def run(self):
            self.gcode.run_script(key)
        return run.__get__(self, self.__class__)

    def stats(self, eventtime):
        if self.overcurrent_switch and self.motor_params_init:
            id_fdb = self._run_script_stats('motor_e_id_fdb', 'MOTOR_GET NUM=1 DATA=7 EXTRUDER=1')()
            iq_fdb = self._run_script_stats('motor_e_iq_fdb', 'MOTOR_GET NUM=1 DATA=8 EXTRUDER=1')()
            overcurrent = math.hypot(float(id_fdb.split('=')[1]), float(iq_fdb.split('=')[1]))
            return (False, f'motor_control: {id_fdb} {iq_fdb} overcurrent={overcurrent}')
        return (True, '')
