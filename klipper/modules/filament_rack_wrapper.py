# Filament rack: RFID query, material lookup, heating and purge (K2 Plus)
#
# Mirrors stock extras/filament_rack_wrapper.cpython-39.so of firmware 1.1.8.0
# (the same file in 1.1.7.0 and 1.1.8.2), its bugs included
# (notes/filament_rack_wrapper.decode.md, notes/issues/filament_rack_wrapper.md).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import logging, threading
import copy, time
import os
import json
from extras.base_info import base_dir
import subprocess

class RemainMaterial:
    def __init__(self, config):
        self.path = os.path.join(
            base_dir, 'creality/userdata/box/remain_material_data.json')
        self.config = config
        self.color = None
        self.type = None
        self.velocity = None
        self.init()
    def init(self):
        data = {}
        if os.path.exists(self.path):
            try:
                with open(self.path, 'r') as file:
                    data = json.load(file)
            except Exception as err:
                logging.error(err)
            if data and 'remain_material' in data:
                self.color = data.get('remain_material', {})['color']
                self.type = data.get('remain_material', {})['type']
                return
        data['remain_material'] = {'color': None, 'type': None}
        try:
            with open(self.path, 'w') as file:
                json.dump(data, file)
        except Exception as err:
            logging.error(err)
    def save(self, color=None, type=None):
        self.color = color
        self.type = type
        data = {}
        try:
            with open(self.path, 'r') as file:
                data = json.load(file)
        except Exception as err:
            logging.error(err)
        data['remain_material'] = {'color': self.color, 'type': self.type}
        logging.info('save: color: %s, type: %s' % (self.color, self.type))
        try:
            with open(self.path, 'w') as file:
                json.dump(data, file)
        except Exception as err:
            logging.error(err)
        self.get_velocity()
    def get_velocity(self):
        self.velocity = self.config.get_printer().lookup_object(
            'filament_rack').get_material_target_speed(type=self.type)
    def get_status(self):
        return {'remain_material_color': self.color,
                'remain_material_type': self.type,
                'remain_material_velocity': self.velocity}

class FilamentRackWrapper:
    def __init__(self, config):
        self.printer = config.get_printer()
        self.reactor = self.printer.get_reactor()
        self.gcode = self.printer.lookup_object('gcode')
        not_pin = config.get('not_pin', None)
        self.addr = config.getint('addr', default=17)
        self.extrude = config.getint('extrude', default=140, minval=0,
                                     maxval=300)
        self.temp = config.getint('temp', default=220, minval=140, maxval=350)
        self.velocity = config.getint('velocity', default=360, minval=0,
                                      maxval=900)
        # Stock reads max_temp_flush_times twice; no value passes both reads.
        self.diff_material_type_min_flush_len = config.getfloat(
            'max_temp_flush_times', default=370, minval=300, maxval=1000)
        self.max_temp_flush_times = config.getint(
            'max_temp_flush_times', default=3, minval=0, maxval=10)
        self.beep_didi_param = config.getfloatlist('didi', default=())
        self.need_clean_length = config.getint('need_clean_length', default=70,
                                               minval=0, maxval=200)
        buttons = self.printer.load_object(config, 'buttons')
        self.material_database = os.path.join(
            base_dir, 'creality/userdata/box/material_database.json')
        self.system_config = os.path.join(
            base_dir, 'creality/userdata/config/system_config.json')
        self._serial = None
        self.toolhead = None
        self.print_stats = None
        self.output_pin_fan0 = None
        self.fan0_last_value = None
        self.can_get_filament_rack = False
        self.can_get_filament_rack_tmp = False
        self.box = None
        if (config.has_section('motor_control') and
                config.getsection('motor_control').getint('switch') == 1):
            self.printer.register_event_handler('auto_addr:start',
                                                self.enable_get_filament)
        else:
            self.printer.register_event_handler('klippy:ready',
                                                self.enable_get_filament)
        self.printer.register_event_handler('klippy:ready', self.find_objs)
        self.gcode.register_command('FILAMENT_RACK', self.cmd_filament_rack)
        self.gcode.register_command('FILAMENT_RACK_FLUSH',
                                    self.cmd_filament_rack_flush)
        self.gcode.register_command('FILAMENT_RACK_SAVE_FAN', self.cmd_save_fan)
        self.gcode.register_command('FILAMENT_RACK_RESTORE_FAN',
                                    self.cmd_restore_fan)
        self.gcode.register_command('FILAMENT_RACK_SET_TEMP',
                                    self.cmd_filament_rack_set_temp)
        self.gcode.register_command('FILAMENT_RACK_PRE_FLUSH',
                                    self.cmd_filament_rack_pre_flush)
        self.gcode.register_command('FILAMENT_RACK_MODIFY',
                                    self.cmd_filament_rack_modify)
        self.gcode.register_command('SET_COOL_TEMP', self.cmd_set_cool_temp)
        self.filament_rack = None
        if not_pin:
            logging.info('[filament rack] not_pin: %s' % not_pin)
            buttons.register_buttons([not_pin], self._button_handler)
        else:
            logging.warning('[filament rack] do not define not_pin')
        self.filament_rack_data = {'vender': '-1', 'color_value': '-1',
                                   'material_type': '-1'}
        self.remain_material = RemainMaterial(config)
    def find_objs(self):
        self._serial = self.printer.lookup_object('serial_485 ' + 'serial485')
        self.toolhead = self.printer.lookup_object('toolhead')
        self.print_stats = self.printer.lookup_object('print_stats')
        self.output_pin_fan0 = self.printer.lookup_object('output_pin fan0')
        self.box = self.printer.lookup_object('box')
        self.remain_material.get_velocity()
    def _button_handler(self, eventtime, state):
        logging.info('[filament rack] not_pin trigger, state: %s' % state)
        if state:
            self.reactor.register_callback(self.send_data)
    def enable_get_filament(self):
        self.can_get_filament_rack = True
    def check_rfid_valid(self, rfid):
        material_type = rfid[12:17]
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get(
                            'id', None)
                        if (material_id is not None and
                                material_type == material_id):
                            self.gcode.respond_info(
                                'material_type: %s' % material_type)
                            return True
        except Exception as err:
            logging.error('material database get extrusion speed: %s' % err)
        return False
    def send_data(self, eventtime=None):
        if self.can_get_filament_rack is False:
            if self.can_get_filament_rack_tmp is True:
                return
            self.can_get_filament_rack_tmp = True
            while self.can_get_filament_rack is False:
                self.reactor.pause(self.reactor.monotonic() + 1)
        background_thread = threading.Thread(target=self.beep)
        background_thread.start()
        cmd = b'\x02'
        addr = b'\x11'  # stock: always 17, the addr option is never used
        timeout = 0.5
        state = b'\xff'
        length = b'\x03'
        data_send = addr + length + state + cmd
        send_data_string = ' '.join(hex(byte) for byte in data_send)
        logging.info('[filament rack] data_send: %s' % send_data_string)
        ret = self._serial.cmd_send_data_with_response(data_send, timeout)
        if ret is None:
            logging.warning('[filament rack] do not get respond')
            return
        rfid = ''.join(chr(byte) for byte in ret[5:-1])
        if len(rfid) == 40 and self.check_rfid_valid(rfid):
            logging.info('[filament rack] rfid: %s' % rfid)
            self.filament_rack_data['vender'] = rfid
            self.filament_rack_data['material_type'] = rfid[11:17]
            self.filament_rack_data['color_value'] = rfid[17:24]
        else:
            logging.warning('[filament rack] rfid[%s] is error' % rfid)
    def beep(self):
        isEnanleBeep = True
        try:
            if os.path.exists(self.system_config):
                with open(self.system_config, 'r') as f:
                    data = json.loads(f.read())
                    if data.get('user_info', {}).get('sound_sw', 1) == 0:
                        isEnanleBeep = False
        except Exception as err:
            logging.error('system config get sound switch: %s' % err)
        if not isEnanleBeep:
            return
        if len(self.beep_didi_param) != 0:
            for index in range(len(self.beep_didi_param)):
                if (index & 1) == 0:
                    try:
                        logging.info('beep')
                        ret = subprocess.check_output(
                            '/usr/bin/beep.sh %s'
                            % str(self.beep_didi_param[index]),
                            shell=True).decode('utf-8')
                        logging.info(ret)
                    except Exception as err:
                        logging.error(err)
                    time.sleep(self.beep_didi_param[index])
                else:
                    time.sleep(self.beep_didi_param[index])
        else:
            try:
                logging.info('beep')
                ret = subprocess.check_output('/usr/bin/beep.sh 0.2',
                                              shell=True).decode('utf-8')
                logging.info(ret)
            except Exception as err:
                logging.error(err)
    def cmd_filament_rack(self, gcmd):
        self.send_data()
    def cmd_set_cool_temp(self, gcmd):
        if self.print_stats.state == 'paused':
            if (self.toolhead.extruder.get_heater().target_temp >=
                    self.toolhead.extruder.get_heater().min_extrude_temp):
                self.gcode.run_script_from_command(
                    'SET_GCODE_VARIABLE MACRO=PRINTER_PARAM '
                    'VARIABLE=hotend_temp VALUE=%s'
                    % self.toolhead.extruder.get_heater().target_temp)
            self.gcode.run_script_from_command('M104 S140')
        elif self.print_stats.state == 'printing':
            logging.warning('unknown action')
        else:
            self.gcode.run_script_from_command('M104 S0')
    def get_status(self, eventtime):
        ret = copy.deepcopy(self.filament_rack_data)
        ret.update(self.remain_material.get_status())
        return ret
    def get_material_target_temp(self, type=None, max=False):
        type_tmp = (self.filament_rack_data['material_type']
                    if type is None else type)
        if type_tmp is None or type_tmp == 'None' or type_tmp == '-1':
            logging.warning('failed to obtain consumable type')
            return self.temp
        type_tmp = type_tmp[1:6]
        temp = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get(
                            'id', None)
                        nozzle_temp = material_list[i].get(
                            'kvParam', {}).get('nozzle_temperature', None)
                        nozzle_max_temp = material_list[i].get(
                            'base', {}).get('maxTemp', None)
                        if (material_id is not None and nozzle_temp is not None
                                and material_id == type_tmp):
                            temp = (int(nozzle_temp) if max is False
                                    else int(nozzle_max_temp))
                            break
        except Exception as err:
            logging.error('material database get nozzle temp: %s' % err)
        if temp is None:
            logging.warning('get material target temp fail')
            return self.temp
        logging.info('get material temp: %d' % temp)
        return temp
    def get_material_target_speed(self, type=None):
        type_tmp = (self.filament_rack_data['material_type']
                    if type is None else type)
        if type_tmp is None or type_tmp == 'None' or type_tmp == '-1':
            logging.warning('failed to obtain consumable type')
            return self.velocity
        type_tmp = type_tmp[1:6]
        speed = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get(
                            'id', None)
                        max_volumetric_speed = material_list[i].get(
                            'kvParam', {}).get('filament_max_volumetric_speed',
                                               None)
                        if (material_id is not None
                                and max_volumetric_speed is not None
                                and material_id == type_tmp):
                            self.gcode.respond_info(
                                'max_volumetric_speed: %s'
                                % max_volumetric_speed)
                            speed = float(max_volumetric_speed) / 2.4
                            break
        except Exception as err:
            logging.error('material database get extrusion speed: %s' % err)
        if speed is None:
            logging.warning('get material extrusion speed fail')
            return self.velocity
        logging.info('get material extrusion speed: %d' % speed)
        return speed * 60
    def get_material_type(self, type=None):
        type_tmp = (self.filament_rack_data['material_type']
                    if type is None else type)
        if type_tmp is None or type_tmp == 'None' or type_tmp == '-1':
            logging.warning('failed to obtain consumable type')
            return None
        type_tmp = type_tmp[1:6]
        meterial_type = None
        try:
            if os.path.exists(self.material_database):
                with open(self.material_database, 'r') as file:
                    data = json.load(file)
                    material_list = data.get('result', {}).get('list', [])
                    for i in range(len(material_list)):
                        material_id = material_list[i].get('base', {}).get(
                            'id', None)
                        meterialType = material_list[i].get('base', {}).get(
                            'meterialType', None)
                        if (material_id is not None and meterialType is not None
                                and material_id == type_tmp):
                            self.gcode.respond_info(
                                'meterialType: %s' % meterialType)
                            meterial_type = meterialType
                            break
        except Exception as err:
            logging.error('material database get extrusion speed: %s' % err)
        if meterial_type is None:
            logging.warning('get material base type fail')
            return None
        logging.info('get next material type: %s' % meterial_type)
        return meterial_type
    def is_different_type_material(self):
        last_material_type = self.get_material_type(
            type=self.remain_material.type)
        current_material_type = self.get_material_type()
        if last_material_type is None or current_material_type is None:
            return False
        if (last_material_type not in current_material_type and
                current_material_type not in last_material_type):
            return True
        last_temp = self.get_material_target_temp(
            type=self.remain_material.type)
        current_temp = self.get_material_target_temp()
        if abs(last_temp - current_temp) > 10:
            return True
        return False
    def quickly_wait_heating(self, set_temp):
        self.gcode.run_script_from_command('M104 S%d' % set_temp)
        target_temp = self.toolhead.extruder.get_heater().target_temp
        while True:
            if self.printer.is_shutdown():
                return
            cur_temp = self.toolhead.extruder.get_heater().smoothed_temp
            if (target_temp - 10 <= cur_temp <= target_temp + 10
                    and self.toolhead.extruder.get_heater().can_extrude):
                break
            self.reactor.pause(self.reactor.monotonic() + 0.5)
        self.gcode.run_script_from_command('G91')
        self.gcode.run_script_from_command('G0 E0.01 F60')
        self.gcode.run_script_from_command('G90')
    def cmd_filament_rack_set_temp(self, gcmd):
        # Compiled by Cython, max() evaluates its second argument first, so stock
        # looks this temperature up before the remaining material's. Two
        # statements keep that order in plain Python too.
        temp = self.get_material_target_temp()
        temp = max(
            self.get_material_target_temp(type=self.remain_material.type), temp)
        logging.info('temp = %s' % temp)
        self.quickly_wait_heating(temp)
        self.gcode.run_script_from_command('M400')
    def cmd_filament_rack_pre_flush(self, gcmd):
        pass
    def blow(self):
        fan0_value = (self.output_pin_fan0.last_value
                      * self.output_pin_fan0.scale)
        self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=255')
        self.gcode.run_script_from_command('G4 P3000')
        self.gcode.run_script_from_command('M400')
        self.gcode.run_script_from_command(
            'SET_PIN PIN=fan0 VALUE=%.2f' % fan0_value)
    def cmd_save_fan(self, gcmd):
        if self.output_pin_fan0 is not None:
            if self.fan0_last_value is None:
                self.fan0_last_value = (self.output_pin_fan0.last_value
                                        * self.output_pin_fan0.scale)
            self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=0.0')
    def cmd_restore_fan(self, gcmd):
        if self.output_pin_fan0 is not None:
            if self.fan0_last_value is not None:
                self.gcode.run_script_from_command(
                    'SET_PIN PIN=fan0 VALUE=%.2f' % self.fan0_last_value)
            self.fan0_last_value = None
    def cmd_filament_rack_flush(self, gcmd):
        self.gcode.run_script_from_command('M106 P0 S50')
        remain_max_temp = self.get_material_target_temp(
            type=self.remain_material.type, max=True)
        remain_temp = self.get_material_target_temp(
            type=self.remain_material.type)
        current_max_temp = self.get_material_target_temp(
            type=self.filament_rack_data['material_type'], max=True)
        current_temp = self.get_material_target_temp(
            type=self.filament_rack_data['material_type'])
        max_temp = max(remain_max_temp, current_max_temp)
        temp = max(remain_temp, current_temp)
        speed = self.get_material_target_speed(
            type=self.filament_rack_data['material_type'])
        flush_len = (self.diff_material_type_min_flush_len
                     if self.is_different_type_material() else self.extrude)
        ignore_ops = ['-1', 'none', 'unknown']
        remain_tmp = self.remain_material.color
        current_tmp = self.filament_rack_data['color_value']
        # Skipped when either colour is unknown. One `not (...)` around the `in`
        # tests is the form that compiles to the tests stock has.
        if not (remain_tmp is None or remain_tmp in ignore_ops or
                current_tmp is None or current_tmp in ignore_ops):
            remain_hex_pairs = [remain_tmp[j:j + 2]
                                for j in range(1, len(remain_tmp), 2)]
            scv = [int(pair, 16) for pair in remain_hex_pairs]
            current_hex_pairs = [current_tmp[j:j + 2]
                                 for j in range(1, len(current_tmp), 2)]
            tcv = [int(pair, 16) for pair in current_hex_pairs]
            flush_len_tmp = self.box.box_action.get_flush_len(scv, tcv)
            if flush_len_tmp:
                flush_len = max(flush_len_tmp, flush_len)
        logging.info(
            'hys: remain_material.color: %s, remain_material.type: %s, '
            'filament_rack_data: %s, remain_max_temp = %s, remain_temp = %s, '
            'current_max_temp = %s, current_temp = %s, '
            % (self.remain_material.color, self.remain_material.type,
               self.filament_rack_data, remain_max_temp, remain_temp,
               current_max_temp, current_temp))
        length = []
        self.box.box_action.cal_flush_list(flush_len, length)
        self.gcode.respond_info(
            'hys: flush_length: %s, length_list: %s, temp: %s, max_temp: %s'
            % (flush_len, length, temp, max_temp))
        velocity = []
        velocity.append(speed)
        for i in range(len(length)):
            if i > 0 and i == len(length) - 1:
                if remain_temp > current_temp:
                    ret = self.box.box_action.check_flush_temp_and_extrude(
                        length[i], self.max_temp_flush_times, temp, max_temp,
                        velocity, max_temp_flush=True)
                else:
                    ret = self.box.box_action.check_flush_temp_and_extrude(
                        length[i], self.max_temp_flush_times, temp, temp,
                        velocity, max_temp_flush=True)
            else:
                if remain_temp >= current_temp:
                    ret = self.box.box_action.check_flush_temp_and_extrude(
                        length[i], i, temp, max_temp, velocity,
                        max_temp_flush=True)
                else:
                    ret = self.box.box_action.check_flush_temp_and_extrude(
                        length[i], i, temp, temp, velocity,
                        max_temp_flush=True)
            if ret is False:
                self.box.box_state.clear_e_err()
                return False
            self.blow()
            if i != len(length) - 1:
                self.box.box_action.nozzle_clean(circle=False)
            else:
                self.box.box_action.nozzle_clean()
        self.remain_material.save(
            color=self.filament_rack_data['color_value'],
            type=self.filament_rack_data['material_type'])
    def cmd_filament_rack_modify(self, gcmd):
        color_value = None
        material_type = None
        vender = None
        try:
            color_value = gcmd.get_command_parameters().get('COLOR_VALUE')
            material_type = gcmd.get_command_parameters().get('MATERIAL_TYPE')
            vender = gcmd.get_command_parameters().get('VENDER')
        except Exception as err:
            logging.warning(err)
            return
        if color_value is None:
            logging.warning('color_value get failed')
            color_value = '-1'
        if material_type is None:
            logging.warning('material_type get failed')
            material_type = '-1'
        if vender is None:
            logging.warning('vender get failed')
            vender = '-1'
        logging.info('vender: %s, color_value: %s, material_type: %s'
                     % (vender, color_value, material_type))
        self.filament_rack_data['material_type'] = material_type
        self.filament_rack_data['color_value'] = color_value
        self.filament_rack_data['vender'] = vender
