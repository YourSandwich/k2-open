# Strain-gauge Z probe and endstop for the K2 Plus (prtouch v3)
#
# Mirrors stock extras/prtouch_v3_wrapper.cpython-39.so of firmware 1.1.8.0
# (the same file in 1.1.7.0 and 1.1.8.2), its bugs included
# (notes/prtouch_v3_wrapper.decode.md, notes/issues/prtouch_v3_wrapper.md).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import sys
sys.path.append('../')
import logging, statistics, time, socket, math, datetime, random
from . import bed_mesh, homing, heaters, print_stats, virtual_sdcard, manual_probe
from . import probe as probes
import copy
from mcu import *
from gcode import *
from toolhead import *
from stepper import *
from configfile import *
from reactor import *
import numpy as np

PRTOUCH_V3_VERSION = 78

PR_ERR_CODE_SWAP_PIN_DETECTI = {'code': 'key761', 'msg': 'PR_ERR_CODE_SWAP_PIN_DETECTI: The synchronization pin test failed, pres_swap_pin={0}, step_swap_pin={1}.', 'values': []}
PR_ERR_CODE_PRES_NOT_BE_SENSED = {'code': 'key762', 'msg': 'PR_ERR_CODE_PRES_NOT_BE_SENSED: The pressure data in channel={0} cannot be properly sensed.', 'values': []}
PR_ERR_CODE_REGION_G29 = {'code': 'key763', 'msg': 'PR_ERR_CODE_REGION_G29: Failed to read the file during area leveling. Procedure.', 'values': []}
PR_ERR_CODE_OUT_MAX_TILT = {'code': 'key764', 'msg': 'PR_ERR_CODE_OUT_MAX_TILT: Scraper warning, horizontal_move_z value is too small, or the hot bed tilt Angle is too large.', 'values': []}
PR_ERR_CODE_G28_ACCU_FAILE = {'code': 'key765', 'msg': 'PR_ERR_CODE_G28_ACCU_FAILE: 精归零失败：传感器灵敏度或线性度异常；或结构刚性异常；或喷头清洁度异常；或请修改测量精度', 'values': []}
PR_ERR_CODE_NEED_RESET_XYZ = {'code': 'key766', 'msg': 'PR_ERR_CODE_NEED_RESET_XYZ: G28 XYZ FAIL,Need to Retry G28!!', 'values': []}
PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT = {'code': 'key768', 'msg': 'PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT: G28 Z try probe out of times.', 'values': []}
PR_ERR_CODE_PLATFORM_DETECTI = {'code': 'key769', 'msg': 'PR_ERR_CODE_PLATFORM_DETECTI: 平台板检测过程中，数据无法达到判断需求，请清理喷嘴后重试!', 'values': []}


class PrtouchPres(object):
    def __init__(self, config: ConfigWrapper, prtouch):
        self.printer = config.get_printer()
        self.prtouch = prtouch
        self.cmd_start, self.cmd_stop, self.cmd_read = None, None, None
        self.mcu_freq = 0
        self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
        self.adc_pins, self.csx_pins = [], []
        for i in range(4):
            x = config.get('pres_adc%d_pin' % i, default=None)
            if x:
                self.adc_pins.append(x)
            x = config.getlist('pres_cs%d_pin' % i, default=None, sep=',', count=2)
            if x:
                self.csx_pins.append(x)
        self.prtouch.check_reise(len(self.adc_pins) == 0 and len(self.csx_pins) == 0, 'PRES',
                                 {'msg': 'The GPIO port of the ADC or CS1237 must be specified.'})
        self.use_adcx = len(self.adc_pins) > 0
        self.sen_cout = len(self.adc_pins) if self.use_adcx else len(self.csx_pins)
        self.swap_pin = config.get('pres_swap_pin')
        self.ppins = self.printer.lookup_object('pins')
        self.mcu = self.ppins.parse_pin(self.swap_pin, True, True)['chip']
        self.oid = self.mcu.create_oid()
        self.use_hx711 = config.getboolean('pres_use_hx711', default=False)
        self.cfg_regs = config.getint('pres_cfg_regs', default=60)
        self.acq_tkms = config.getfloat('pres_acq_tkms', default=1.0 if self.use_adcx else 12.0 if self.use_hx711 else (
            0.78125 if self.cfg_regs & 48 == 48 else 1.5625), minval=0.1, maxval=1000)
        self.tri_hold = list(config.getintlist('pres_tri_hold', default=(3, 3072, 0) if self.use_adcx else (2000, 20000, 1000)))
        self.tri_fter = config.getfloatlist('pres_tri_fter', sep=',', default=(5, 1, 0.8), count=3)
        self.cal_fter = config.getfloatlist('pres_cal_fter', sep=',', default=(5, 1, 0), count=3)
        self.ded_tkms = config.getfloat('pres_ded_tkms', default=12.0 if self.use_hx711 else 128.0, minval=0, maxval=2000)
        self.chk_hold = config.getint('pres_chk_hold', default=15000, minval=0)
        self.test_pres_amplitude_cnt = config.getint('TEST_PRES_AMPLITUDE_CNT', default=20)
        self.test_pres_amplitude_threshold = config.getint('TEST_PRES_AMPLITUDE_THRESHLD', default=3000)
        self.test_pres_amplitude_scale = config.getint('TEST_PRES_AMPLITUDE_SCALE', default=60)
        self.test_pres_amplitude_read_cnt = config.getint('TEST_PRES_AMPLITUDE_READ_CNT', default=128)
        self.mcu.register_config_callback(self._build_config)
        self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
        self.gcode = self.printer.lookup_object('gcode')
        self.gcode.register_command('TEST_PRES', self.cmd_TEST_PRES, desc=self.cmd_TEST_PRES_help)
        self.gcode.register_command('READ_PRES', self.cmd_READ_PRES, desc=self.cmd_READ_PRES_help)
        self.gcode.register_command('TEST_PRES_AMPLITUDE', self.cmd_TEST_PRES_AMPLITUDE, desc=self.cmd_TEST_PRES_AMPLITUDE_help)
        self.cmd_test = None
        self.test_pres_amplitude_file = None
        self.test_pres_amplitude_loop_cnt = 0
        self.pres_data_amplitude = [[], [], [], []]
        self.pres_diff_isOK_cnt = [0, 0, 0, 0]
        self.prtouch.prtouch_state['pres_state'] = True
        self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]

    def _build_config(self):
        self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')
        swap_par = self.ppins.parse_pin(self.swap_pin, True, True)
        for idx, adc in enumerate(self.adc_pins):
            adc_par = self.ppins.parse_pin(adc, True, True)
            self.mcu.add_config_cmd('config_prtouch_pres oid=%d idx=%d swp_pin=%s clk_pin=%s sdo_pin=%s' % (
                self.oid, idx, swap_par['pin'], adc_par['pin'], adc_par['pin']))
        for idx, csx in enumerate(self.csx_pins):
            clk_par, sdo_par = self.ppins.parse_pin(csx[0], True, True), self.ppins.parse_pin(csx[1], True, True)
            self.mcu.add_config_cmd('config_prtouch_pres oid=%d idx=%d swp_pin=%s clk_pin=%s sdo_pin=%s' % (
                self.oid, idx, swap_par['pin'], clk_par['pin'], sdo_par['pin']))
        self.cmd_start = self.mcu.lookup_query_command(
            'start_prtouch_pres oid=%c cfg_regs=%c acq_tick=%u ned_tftr=%c ned_hftr=%c ned_lftr=%u min_hold=%i max_hold=%i add_hold=%i lmt_dead=%u',
            'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_pres oid=%c sta_swap=%c',
                                                      'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.cmd_read = self.mcu.lookup_query_command(
            'read_prtouch_pres oid=%c is_src=%c ch=%c idx=%c len=%c',
            'resault_prtouch_pres oid=%c tri_chxs=%c buf_len=%c ch=%c idx=%c len=%c ticks=%.*s datas=%.*s', oid=self.oid)

    def _handle_resault(self, params):
        ch = params['ch']
        self.pres_time[ch].extend([self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d))
                                   for d in self.prtouch.unzip_data(params['ticks'], False)[1]])
        self.pres_data[ch].extend(self.prtouch.unzip_data(params['datas'], True)[1])
        cnt = self.test_pres_amplitude_read_cnt
        if len(self.pres_time[0]) >= cnt and self.test_pres_amplitude_loop_cnt > 0:
            self.test_pres_amplitude_file.write('TEST_PRES_AMPLITUDE_%d,' % (self.test_pres_amplitude_cnt - self.test_pres_amplitude_loop_cnt) + '\n')
            info_fun = lambda d: 'CFG,0x%02X,MIN,%.4f,MAX,%.4f,DIF,%.4f,AVG,%.4f\n' % (
                self.cfg_regs, min(d), max(d), max(d) - min(d), sum(d) / len(d))
            for i in range(self.sen_cout):
                diff = max(self.pres_data[i][-cnt:]) - min(self.pres_data[i][-cnt:])
                self.pres_diff_isOK_cnt[i] += 1 if diff < self.test_pres_amplitude_threshold else 0
                self.pres_data_amplitude[i].append(diff)
                self.test_pres_amplitude_file.write('PRES_DATA_CH%d_INFO,' % i + info_fun(self.pres_data[i][-cnt:]))
            for i in range(self.sen_cout):
                self.test_pres_amplitude_file.write('PRES_DATA_CH%d_SRC,' % i + str(self.pres_data[i][-cnt:]).replace('[', '').replace(']', '') + '\n')
            self.test_pres_amplitude_loop_cnt -= 1
            self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]

    def get_bst_time(self):
        params = self.cmd_read.send([self.oid, 2, 0, 0, 0])
        buf_len, tri_chxs = params['buf_len'], params['tri_chxs']
        if self.prtouch.msg_show:
            self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
            for i in range(self.sen_cout):
                idx = 0
                while idx < buf_len:
                    params = self.cmd_read.send([self.oid, 0, i, idx, buf_len - idx])
                    self._handle_resault(params)
                    idx += params['len']
            for i in range(self.sen_cout):
                self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
                self.prtouch.print_msg('PRES_TIME_CH%d_FTR' % i, msg=str([round(t, 4) for t in self.pres_time[i]]))
                self.prtouch.print_msg('PRES_DATA_CH%d_FTR_WAVE' % i, msg=str(self.pres_data[i]))
        self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
        for i in range(self.sen_cout):
            idx = 0
            while idx < buf_len:
                params = self.cmd_read.send([self.oid, 1, i, idx, buf_len - idx])
                self._handle_resault(params)
                idx += params['len']
        for i in range(self.sen_cout):
            self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
            self.prtouch.print_msg('PRES_TIME_CH%d_SRC' % i, msg=str([round(t, 4) for t in self.pres_time[i]]))
            self.prtouch.print_msg('PRES_DATA_CH%d_SRC_WAVE' % i, msg=str(self.pres_data[i]))
        for i in range(len(self.pres_data)):
            if ((1 << i) & tri_chxs) == 0:
                continue
            self.pres_data[i] = self.pres_data[i] if self.pres_data[i][0] < self.pres_data[i][-1] else [-x for x in self.pres_data[i]]
            if self.cal_fter[0] != 0:
                self.pres_data[i][0] = sorted(self.pres_data[i][:5])[2]
                for j in range(1, len(self.pres_data[i]) - 2, 1):
                    p_abs = [abs(p - self.pres_data[i][j - 1]) for p in self.pres_data[i][j:(
                        j + self.cal_fter[0] if j + self.cal_fter[0] <= len(self.pres_data[i]) else len(self.pres_data[i]))]]
                    self.pres_data[i][j] = self.pres_data[i][j:j + self.cal_fter[0]][p_abs.index(min(p_abs))]
            if self.cal_fter[1] != 0:
                min_data = sorted(self.pres_data[i])[int(len(self.pres_data[i]) // 3):int(len(self.pres_data[i]) * 2 // 3)]
                min_val = sum(min_data) / len(min_data)
                self.pres_data[i] = [d - min_val for d in self.pres_data[i]]
            if self.cal_fter[2] != 0:
                for j in range(1, len(self.pres_data[i])):
                    self.pres_data[i][j] = self.pres_data[i][j] * self.cal_fter[2] + self.pres_data[i][j - 1] * self.cal_fter[2]
        bst_times, tri_time, bst_indx = [], 0, 0
        for i in range(len(self.pres_time)):
            if ((1 << i) & tri_chxs) == 0:
                continue
            self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
            self.prtouch.print_msg('PRES_DATA_CH%d_CAL_WAVE' % i, msg=str([round(d, 0) for d in self.pres_data[i]]))
            d_min, d_max = min(self.pres_data[i]), max(self.pres_data[i])
            self.pres_data[i] = [(d - d_min) / (d_max - d_min) for d in self.pres_data[i]]
            angle = math.atan((self.pres_data[i][-1] - self.pres_data[i][0]) / 1.0) * 1.2
            sin_angle, cos_angle = math.sin(-angle), math.cos(-angle)
            self.pres_data[i] = [(j / len(self.pres_data[i]) - 0) * sin_angle + (p - 0) * cos_angle + 0
                                 for j, p in enumerate(self.pres_data[i])]
            bst_indx = self.pres_data[i].index(min(self.pres_data[i]))
            bst_times.append(self.pres_time[i][bst_indx])
            self.prtouch.print_msg('PRES_BEST_CH%d' % i, 'best_indx=%d best_time=%.3f tri_time=%.3f' % (bst_indx, bst_times[-1], tri_time))
            self.prtouch.print_msg('PRES_DATA_CH%d_CAL_TURN' % i, msg=str(bst_indx))
        return bst_indx, sum(bst_times) / len(bst_times) if tri_chxs else -1, tri_time, buf_len

    cmd_READ_PRES_help = 'Read the pres data.'

    def cmd_READ_PRES(self, gcmd: GCodeCommand):
        cnt = gcmd.get_int('C', default=128)
        self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
        self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
        self.prtouch.print_msg('READ_PRES', 'Pres acq_tkms:{} ded_tkms:{}'.format(self.acq_tkms, self.ded_tkms))
        self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0), 0, 0, 0, 128, 128, 0, int(self.ded_tkms)])
        while len(self.pres_time[0]) < cnt:
            self.prtouch.delay_s(0.05)
        self.cmd_stop.send([self.oid, 1])
        info_fun = lambda lst, ft: ('[CFG=0x%02X MIN=%.4f MAX=%.4f DIF=%.4f AVG=%.4f] ' if ft else
                                    '[CFG=0x%02X MIN=%.0f MAX=%.0f DIF=%.0f AVG=%.0f] ') % (
            self.cfg_regs, min(lst), max(lst), max(lst) - min(lst), sum(lst) / len(lst))
        for i in range(self.sen_cout):
            self.pres_time[i] = [t - self.pres_time[i][idx] for idx, t in enumerate(self.pres_time[i][1:])]
            self.prtouch.print_msg('PRES_TIME_CH%d_SRC_WAVE' % i, msg=str([round(t, 4) for t in self.pres_time[i][-cnt:]]), force=True)
            self.prtouch.print_msg('PRES_DATA_CH%d_FTR_WAVE' % i, msg=str(self.pres_data[i][-cnt:]), force=True)
        for i in range(self.sen_cout):
            self.prtouch.print_msg('PRES_TIME_CH%d_INFO' % i, msg=info_fun(self.pres_time[i][-cnt:], True), force=True)
        for i in range(self.sen_cout):
            self.prtouch.print_msg('PRES_DATA_CH%d_INFO' % i, msg=info_fun(self.pres_data[i][-cnt:], False), force=True)

    cmd_TEST_PRES_AMPLITUDE_help = 'Product mode test of pressure sensor amplitude,when open the E motor fan and the heating fan.'

    def cmd_TEST_PRES_AMPLITUDE(self, gcmd):
        self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='Start', force=True)
        self.prtouch.prtouch_state['pres_state'] = True
        self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]
        self.test_pres_amplitude_loop_cnt = self.test_pres_amplitude_cnt
        try:
            base_dir = '/mnt/UDISK'
            self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
            test_pres_amplitude_path = os.path.join(base_dir, 'creality/userdata/pres_test/')
            if not os.path.exists(test_pres_amplitude_path):
                os.mkdir(test_pres_amplitude_path)
            self.test_pres_amplitude_file = open(test_pres_amplitude_path + 'test_pres_amplitude.csv', 'w')
            self.gcode.run_script_from_command('M104 S50')
            self.prtouch.disturb_ctl(True)
            self.prtouch.delay_s(10)
            self.pres_diff_isOK_cnt = [0, 0, 0, 0]
            self.pres_data_amplitude = [[], [], [], []]
            self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
            self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0), 0, 0, 0, 128, 128, 0, int(self.ded_tkms)])
            time_out = self.test_pres_amplitude_cnt * 20
            while self.test_pres_amplitude_loop_cnt:
                self.prtouch.delay_s(0.05)
                time_out -= 1
                if time_out == 0:
                    raise ValueError('TEST_PRES_AMPLITUDE TIMEOUT')
            self.cmd_stop.send([self.oid, 1])
            for i in range(self.sen_cout):
                scale = self.pres_diff_isOK_cnt[i] / self.test_pres_amplitude_cnt * 100
                data_str = 'CH{},PASS,{},Scale,{:.2f}%,ok_cnt,{},test_cnt,{},ok_thrs,{},(>={}% is PASS),pres_data_amplitude,{}\n'.format(
                    i, 'True' if scale >= self.test_pres_amplitude_scale else 'False', scale, self.pres_diff_isOK_cnt[i],
                    self.test_pres_amplitude_cnt, self.test_pres_amplitude_threshold, self.test_pres_amplitude_scale,
                    str(self.pres_data_amplitude[i]).replace('[', '').replace(']', ''))
                self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg=data_str, force=True)
                self.test_pres_amplitude_file.write(data_str)
                if i == 0:
                    self.prtouch.prtouch_state['pres_state'] = True if scale >= self.test_pres_amplitude_scale else False
                    self.prtouch.prtouch_state['pres_data'] = [data for data in self.pres_data_amplitude[i]]
            self.gcode.run_script_from_command('M104 S0')
            self.prtouch.disturb_ctl(False)
            if self.test_pres_amplitude_file is not None:
                self.test_pres_amplitude_file.close()
            self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='Finish', force=True)
        except Exception as err:
            self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='ERROR', force=True)
            self.cmd_stop.send([self.oid, 1])
            self.prtouch.prtouch_state['pres_state'] = False
            self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]
            self.gcode.run_script_from_command('M104 S0')
            self.prtouch.disturb_ctl(False)
            if self.test_pres_amplitude_file is not None:
                self.test_pres_amplitude_file.close()
            logging.error(err)

    cmd_TEST_PRES_help = 'Test the pres for trigger.'

    def cmd_TEST_PRES(self, gcmd: GCodeCommand):
        self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0),
                             int(self.tri_fter[0]), int(self.tri_fter[1]), int(self.tri_fter[2] * 1000),
                             self.tri_hold[0], self.tri_hold[1], self.tri_hold[2], int(self.ded_tkms)])
        while self.cmd_read.send([self.oid, 2, 0, 0, 0])['tri_chxs'] == 0:
            self.prtouch.delay_s(0.1)
        self.cmd_stop.send([self.oid, 1])
        bst_indx, bst_time, tri_time, buf_len = self.get_bst_time()
        self.prtouch.print_msg('DEBUG', 'bst_time=%.4f, tri_time=%.4f' % (bst_time, tri_time))


class PrtouchStep(object):
    def __init__(self, config: ConfigWrapper, prtouch):
        self.printer, self.config = config.get_printer(), config
        self.prtouch = prtouch
        self.toolhead = None
        self.cmd_start, self.cmd_stop = None, None
        self.cmd_read, self.cmd_cnt, self.per_step_mm, self.mcu_freq, self.acq_tkms = None, None, 0, 0, 1.0
        self.steppers = [None, None, None]
        self.tri_sped, self.rdy_sped = config.getfloat('speed', default=1.0, above=0.0), config.getsection('bed_mesh').getfloat('speed', default=100)
        self.stp_base = config.getfloat('step_stp_base', default=2 if config.has_section('tmc2209 stepper_z') else 1)
        self.ppins = self.printer.lookup_object('pins')
        self.swap_pin = self.ppins.parse_pin(config.get('step_swap_pin'), True, True)
        self.mcu = self.swap_pin['chip']
        self.oid = self.mcu.create_oid()
        self.mcu.register_config_callback(self.build_config)

    def build_config(self):
        self.acq_tkms = self.config.getfloat('step_acq_tkms', default=self.prtouch.pres.acq_tkms / 2.0, minval=0.01, maxval=1000)
        self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')
        self.toolhead = self.printer.lookup_object('toolhead')
        for stepper in self.toolhead.get_kinematics().get_steppers():
            self.steppers[0] = stepper if stepper.is_active_axis('x') else self.steppers[0]
            self.steppers[1] = stepper if stepper.is_active_axis('y') else self.steppers[1]
            self.steppers[2] = stepper if stepper.is_active_axis('z') else self.steppers[2]
        self.per_step_mm = self.stp_base * self.steppers[2].get_step_dist()
        self.mcu.add_config_cmd('config_prtouch_step oid=%d oid_xstp=%d oid_ystp=%d oid_zstp=%d swp_pin=%s' % (
            self.oid, self.steppers[0].get_oid(), self.steppers[1].get_oid(), self.steppers[2].get_oid(), self.swap_pin['pin']))
        self.cmd_start = self.mcu.lookup_query_command('start_prtouch_step oid=%c aqc_tick=%u',
                                                       'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_step oid=%c',
                                                      'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.cmd_read = self.mcu.lookup_query_command(
            'read_prtouch_step oid=%c idx=%c len=%c',
            'resault_prtouch_step oid=%c buf_len=%c idx=%c len=%c ticks=%.*s datas=%.*s', oid=self.oid)
        self.cmd_cnt = self.mcu.lookup_query_command('cont_prtouch_step oid=%c',
                                                     'resault_prtouch_step_cnt oid=%c cnt_x=%i cnt_y=%i cnt_z=%i', oid=self.oid)

    def get_bst_zoft(self, pres_bst_time):
        params = self.cmd_read.send([self.oid, 0, 0])
        buf_len, idx, step_time, step_data = params['buf_len'], 0, [], []
        while idx < buf_len:
            params = self.cmd_read.send([self.oid, idx, buf_len - idx])
            step_time.extend([self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d))
                              for d in self.prtouch.unzip_data(params['ticks'], False)[1]])
            step_data.extend([round(self.steppers[2].mcu_to_commanded_position(d), 3)
                              for d in self.prtouch.unzip_data(params['datas'], True)[1]])
            idx += params['len']
        step_time = [t - step_time[-1] for t in step_time]
        if pres_bst_time <= -1:
            return step_time[-1], step_data[-1], 0, -1, 0
        bst_indx = min(enumerate(step_time), key=lambda x: abs(x[1] - pres_bst_time))[0]
        bst_zpos = step_data[bst_indx]
        bst_zoft = step_data[-1] - bst_zpos
        self.prtouch.print_msg('STEP_TIME', msg=str([round(t, 4) for t in step_time]))
        self.prtouch.print_msg('STEP_DATA', msg=str([round(t, 4) for t in step_data]))
        return bst_indx, step_time[bst_indx], step_data[-1], bst_zpos, abs(bst_zoft)


class PrtouchApax(object):
    def __init__(self, config: ConfigWrapper, prtouch):
        self.printer = config.get_printer()
        self.prtouch = prtouch
        self.cmd_start, self.cmd_stop = None, None
        self.toolhead = None
        self.mcu_freq, self.oid_estp = None, None
        self.mcu = prtouch.pres.mcu
        self.oid = prtouch.pres.oid
        self.per_step_mm, self.activate = 0, False
        self.chk_info = [[0x0FFFFFFF, -0x0FFFFFFF, 0, 0, 0, False, []] for _ in range(prtouch.pres.sen_cout)]
        self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
        self.dbg_file, self.sys_limt, self.pas_fila = [], [], {}
        self.run_limt = config.getfloatlist('apax_run_limt', default=[5000, 5000, 500, 5])
        self.apa_limt = config.getfloatlist('apax_apa_limt', default=[20, 180])
        self.run_cont = config.getint('apax_run_cont', default=51, minval=3, maxval=100)
        self.run_pose = config.getfloatlist('apax_pos_star', default=[10.8, 20, 0.28, 180])
        self.run_frdo = config.getfloat('apax_run_frdo', default=1.0, minval=1.0, maxval=5.0)
        self.max_pavl = config.getfloatlist('apax_max_pavl', default=[0.1, 0.16])
        self.ned_hold = config.getint('apax_ned_hold', default=50000, minval=6000, maxval=100000)
        self.oft_rest = config.getfloat('apax_oft_rest', default=0.0, minval=-0.1, maxval=0.1)
        self.stp_base = config.getfloat('apax_stp_base', default=2 if config.has_section('tmc2209 extruder') else 1)
        self.spx_cont = config.getint('apax_spx_cont', default=3, minval=3, maxval=10)
        self.sys_pavl = 0.04 if prtouch.std_prfs is None else prtouch.std_prfs.getfloat('apax_sys_pavl', 0.04)
        self.cal_fter = config.getfloatlist('apax_cal_fter', sep=',', default=(1, 0), count=2)
        self.cfg_regs = config.getint('pres_cfg_regs', default=60)
        self.acq_tkms = config.getfloat('apax_acq_tkms', default=1.0 if prtouch.pres.use_adcx else (
            0.78125 if self.cfg_regs & 48 == 48 else 1.5625), minval=0.1, maxval=1000)
        self.rdy_sped = config.getsection('bed_mesh').getfloat('speed', default=100)
        self.mcu.register_config_callback(self._build_config)
        self.mcu.register_response(self._handle_resault, 'resault_prtouch_apax', self.oid)
        self.ppins = self.printer.lookup_object('pins')
        self.activate = self.mcu == self.ppins.parse_pin(config.getsection('extruder').get('step_pin'), True, True)['chip']
        if self.activate:
            self.gcode = self.printer.lookup_object('gcode')
            self.gcode.register_command('WAVE_APAX', self.cmd_WAVE_APAX, desc=self.cmd_WAVE_APAX_help)
            self.gcode.register_command('AUTO_APAX', self.cmd_AUTO_APAX, desc=self.cmd_AUTO_APAX_help)
            self.gcode.register_command('TEST_APAX', self.cmd_TEST_APAX, desc=self.cmd_TEST_APAX_help)
            self.gcode.register_command('PRES_CHECK', self.cmd_PRES_CHECK, desc=self.cmd_PRES_CHECK_help)

    def _build_config(self):
        self.toolhead = self.printer.lookup_object('toolhead')
        p_extruder = self.printer.lookup_object('extruder')
        self.per_step_mm = self.stp_base * p_extruder.extruder_stepper.stepper.get_step_dist()
        self.oid_estp = p_extruder.extruder_stepper.stepper.get_oid()
        self.mcu.add_config_cmd('config_prtouch_apax oid=%d oid_estp=%d' % (self.oid, self.oid_estp))
        self.cmd_start = self.mcu.lookup_query_command('start_prtouch_apax oid=%c cfg_regs=%c acq_tick=%u',
                                                       'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_apax oid=%c',
                                                      'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
        self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')

    def _handle_resault(self, params):
        sen_idx, len_data = params['ch'], params['len']
        tmp_time = [self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d))
                    for d in self.prtouch.unzip_data(params['ticks'], False)[1]]
        tmp_data = self.prtouch.unzip_data(params['datas'], True)[1]
        tmp_espd = [round(self.per_step_mm / (v / self.mcu_freq) if v else 0, 3)
                    for v in self.prtouch.unzip_data(params['espds'], False)[1]]
        if self.chk_info[sen_idx][5] is True:
            self.chk_info[sen_idx][6].extend(tmp_data)
            if len(self.chk_info[sen_idx][6]) < 6:
                return
            for i in range(1, len(self.chk_info[sen_idx][6]) - 5, 1):
                v_abs = [abs(self.chk_info[sen_idx][6][i + j] - self.chk_info[sen_idx][6][i]) for j in range(5)]
                self.chk_info[sen_idx][6][i] = self.chk_info[sen_idx][6][i + v_abs.index(min(v_abs))]
            for v in self.chk_info[sen_idx][6][:-6]:
                self.chk_info[sen_idx][4] += 1
                if self.chk_info[sen_idx][4] >= 32:
                    self.chk_info[sen_idx][0] = min(self.chk_info[sen_idx][0], v)
                    self.chk_info[sen_idx][1] = max(self.chk_info[sen_idx][1], v)
                    self.chk_info[sen_idx][3] += v
            self.chk_info[sen_idx][6] = self.chk_info[sen_idx][6][len(self.chk_info[sen_idx][6]) - 6:]
            return
        self.apax_time[sen_idx].extend(tmp_time)
        self.apax_data[sen_idx].extend(tmp_data)
        self.apax_espd[sen_idx].extend(tmp_espd)
        max_cnt = int(60.0 / self.acq_tkms)
        self.apax_time[sen_idx] = self.apax_time[sen_idx][len(self.apax_time[sen_idx]) - max_cnt:] if len(self.apax_time[sen_idx]) > int(max_cnt * 1.2) else self.apax_time[sen_idx]
        self.apax_data[sen_idx] = self.apax_data[sen_idx][len(self.apax_data[sen_idx]) - max_cnt:] if len(self.apax_data[sen_idx]) > int(max_cnt * 1.2) else self.apax_data[sen_idx]
        self.apax_espd[sen_idx] = self.apax_espd[sen_idx][len(self.apax_espd[sen_idx]) - max_cnt:] if len(self.apax_espd[sen_idx]) > int(max_cnt * 1.2) else self.apax_espd[sen_idx]
        if self.prtouch.msg_show and len(self.dbg_file):
            for i in range(len_data):
                self.dbg_file[sen_idx].write('%.3f\t%d\t%.6f\n' % (self.apax_time[sen_idx][-len_data + i], self.apax_data[sen_idx][-len_data + i],
                                                                   self.apax_espd[sen_idx][-len_data + i]))
            self.prtouch.print_msg('APAX_CH%d_CHART' % sen_idx, str([a for a in self.apax_data[sen_idx][-len_data:]]))
            self.prtouch.print_msg('APAX_CH%d_CHART' % (sen_idx + 2), str([a for a in self.apax_espd[sen_idx][-len_data:]]))

    cmd_PRES_CHECK_help = 'Dynamic detection of strain gauge.'

    def cmd_PRES_CHECK(self, gcmd: GCodeCommand):
        is_run = gcmd.get_int('RUN', 1)
        if is_run:
            self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
            self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0) if is_run else 0])
            self.chk_info = [[268435455, -268435455, 0, 0, 0, True, []] for _ in range(self.prtouch.pres.sen_cout)]
        else:
            self.cmd_stop.send([self.oid])
            for ch in range(self.prtouch.pres.sen_cout):
                min_val, max_val, avg_val, sum_val, len_cnt, sta, vals = self.chk_info[ch]
                avg_val = sum_val / (len_cnt if len_cnt > 0 else 1)
                self.prtouch.print_msg('PRES_CHECK_INFO_CH%d' % ch, 'min=%d, max=%d, avg=%d, dif=%d, len=%d' % (
                    min_val, max_val, avg_val, max_val - min_val, len_cnt))
                self.prtouch.check_reise(max_val - min_val < self.prtouch.pres.chk_hold, 'PRES_CHECK', PR_ERR_CODE_PRES_NOT_BE_SENSED, [ch])
                self.prtouch.print_msg('PRES_CHECK_STA_CH%d' % ch, 'SUCCESS: Strain gauge dynamic detection passed.')
            self.chk_info = [[268435455, -268435455, 0, 0, 0, False, []] for _ in range(self.prtouch.pres.sen_cout)]

    cmd_WAVE_APAX_help = 'Real-time reading and drawing pressure waveform on the host computer.'

    def cmd_WAVE_APAX(self, gcmd: GCodeCommand):
        is_run = gcmd.get_int('RUN', 1)
        if is_run:
            if self.prtouch.msg_show:
                for i in range(len(self.dbg_file)):
                    self.dbg_file[i].close()
                self.dbg_file = []
                for i in range(self.prtouch.pres.sen_cout):
                    file_path = os.path.join(os.getcwd(), 'apax_data')
                    if not os.path.exists(file_path):
                        os.mkdir(file_path)
                    file_path = os.path.join(file_path, datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + '_CH%d.txt' % i)
                    self.dbg_file.append(open(file_path, 'w'))
                    self.dbg_file[-1].write('Time\tData\tEpsd\t')
                    self.dbg_file[-1].write('\n')
            self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
            self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0) if is_run else 0])
        else:
            self.cmd_stop.send([self.oid])
            for i in range(len(self.dbg_file)):
                self.dbg_file[i].close()
            self.dbg_file = []

    cmd_AUTO_APAX_help = 'The dynamic pa detection starts(RUN_TYPE=0:Stop, =1:Only run e before print, =2:Run xyze before print, =3:Run in printing)'

    def cmd_AUTO_APAX(self, gcmd: GCodeCommand):  # stock: at the defaults too few samples are kept to compute a value
        run_type = gcmd.get_int('RUN_TYPE', default=0)
        noz_dlen = gcmd.get_float('NOZ_DLEN', default=0.4)
        fil_dlen = gcmd.get_float('FIL_DLEN', default=1.75)
        idx_fila = gcmd.get_int('IDX_FILA', default=None)
        self.run_cont = gcmd.get_int('CUT_CONT', self.run_cont)
        if idx_fila and idx_fila in self.pas_fila:
            self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.pas_fila[idx_fila])
            return
        if run_type == 0:
            self.cmd_stop.send([self.oid])
            return
        p_extruder = self.printer.lookup_object('extruder')
        noz_temp = gcmd.get_float('NOZ_TEMP', p_extruder.get_heater().smoothed_temp if p_extruder.get_heater().target_temp == 0
                                  else p_extruder.get_heater().target_temp)
        if noz_temp < p_extruder.heater.min_extrude_temp:
            self.prtouch.print_msg('ERROR', 'The target temperature of the nozzle is lower than the temperature required for normal extrusion of consumables.')
            return
        if run_type == 3:
            self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0)])
            return
        old_pose = self.toolhead.get_position()[3]
        self.prtouch.run_script_from_command('M104 S%d' % noz_temp)
        self.prtouch.run_script_from_command('TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d' % (noz_temp - 5, noz_temp + 5))
        self.sys_pavl = self.printer.lookup_object('extruder').extruder_stepper.pressure_advance
        self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % 0.0)
        self.sys_limt = [self.toolhead.get_max_accel(), self.toolhead.requested_accel_to_decel,
                         self.toolhead.get_max_velocity_only(), self.toolhead.square_corner_velocity]
        self.prtouch.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            self.run_limt[0], self.run_limt[1], self.run_limt[2], self.run_limt[3]))
        max_e_spd = min_e_spd = 1
        if run_type == 1:
            self.prtouch.run_script_from_command('G92 E0')
            self.prtouch.run_script_from_command('M83')
            max_e_spd = self.apa_limt[1] * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
            min_e_spd = self.apa_limt[0] * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
            self.prtouch.print_msg('DEBUG', 'max_e_spd=%.3f, min_e_spd=%.3f' % (max_e_spd, min_e_spd))
            self.prtouch.run_script_from_command('WAVE_APAX RUN=1')
            self.prtouch.delay_s(0.1)
            for i in range(self.run_cont):
                self.prtouch.run_script_from_command('G1 E%.3f F%.3f' % (self.run_frdo * max_e_spd * (self.max_pavl[1] * 1.2), abs(max_e_spd) * 60))
                self.prtouch.run_script_from_command('G1 E%.3f F%.3f' % (self.run_frdo * min_e_spd * (self.max_pavl[0] * 1.2), abs(min_e_spd) * 60))
            self.toolhead.wait_moves()
            self.prtouch.delay_s(0.2)
            self.prtouch.run_script_from_command('M82')
            self.prtouch.run_script_from_command('WAVE_APAX RUN=0')
        elif run_type == 2:
            ck_g28l = self.toolhead.kin.limits
            if ck_g28l[0][0] > ck_g28l[0][1] or ck_g28l[1][0] > ck_g28l[1][1] or ck_g28l[2][0] > ck_g28l[2][1]:
                self.prtouch.print_msg('ERROR', 'Run G28 to zero out their kinematic_position, or run SET_KINEMATIC_POSITION to force zero.')
                return
            self.prtouch.gcode_move(self.run_pose[:3], self.rdy_sped)
            run_max_len = self.apa_limt[1] * self.max_pavl[1] * 1.2
            run_min_len = self.apa_limt[0] * self.max_pavl[0] * 1.2
            run_cnt = math.floor(self.run_pose[3] / (run_max_len + run_min_len))
            e_max_len = run_max_len * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
            e_min_len = run_min_len * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
            max_e_spd = self.apa_limt[1] * noz_dlen * e_max_len / (math.pi * (fil_dlen / 2) ** 2)
            min_e_spd = self.apa_limt[0] * noz_dlen * e_min_len / (math.pi * (fil_dlen / 2) ** 2)
            self.prtouch.run_script_from_command('G92 E0\nM83\nG91\nWAVE_APAX RUN=1')
            self.prtouch.delay_s(0.1)
            for i in range(math.ceil(self.run_cont / run_cnt)):
                self.prtouch.run_script_from_command('G1 X%.2f F%.3f' % (i * 2, abs(self.apa_limt[1]) * 60))
                for j in range(run_cnt):
                    self.prtouch.run_script_from_command('G1 Y%.3f E%.3f F%.3f' % (
                        [1, -1][i % 2] * j * run_max_len, self.run_frdo * e_max_len, abs(self.apa_limt[1]) * 60))
                    self.prtouch.run_script_from_command('G1 Y%.3f E%.3f F%.3f' % (
                        [1, -1][i % 2] * j * run_min_len, self.run_frdo * e_min_len, abs(self.apa_limt[0]) * 60))
            self.toolhead.wait_moves()
            self.prtouch.delay_s(0.2)
            self.prtouch.run_script_from_command('G90\nM82\nWAVE_APAX RUN=0')
        self.prtouch.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%.3f' % (
            self.sys_limt[0], self.sys_limt[1], self.sys_limt[2], self.sys_limt[3]))
        self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.sys_pavl)
        self.prtouch.run_script_from_command('G92 E%f' % old_pose)
        max_e_spd, min_e_spd = math.floor(max_e_spd), math.floor(min_e_spd)
        fifo_cnt = int((self.max_pavl[1] + self.max_pavl[0]) * 1.1 / (self.acq_tkms / 1000))
        if len(self.apax_time[0]) < fifo_cnt:
            self.prtouch.print_msg('ERROR', 'Run Error!! No data was received and the PA value could not be calculated. data_len=%d, need_len=%d' % (
                len(self.apax_time[0]), fifo_cnt))
            return
        pa_up_vals = [self.sys_pavl]
        pa_down_vals = [self.sys_pavl]
        for ch_time, ch_espd, ch_data in zip(self.apax_time, self.apax_espd, self.apax_data):
            if len(ch_espd) < 1 or len(ch_data) < 1:
                break
            for i in range(1, len(ch_espd), 1):
                if round(ch_espd[i]) != round(ch_espd[i - 1]):
                    ch_time, ch_espd, ch_data = ch_time[i:], ch_espd[i:], ch_data[i:]
                    break
            if abs(max(ch_data[:int(len(ch_data) // 3)]) - min(ch_data[:int(len(ch_data) // 3)])) < self.ned_hold:
                self.prtouch.print_msg('ERROR', 'Run Error!! No filament extrusion was detected, or the consumable extrusion was abnormal.')
                return
            if self.cal_fter[0] != 0:
                ch_espd[0] = sorted(ch_espd[:5])[2]
                for j in range(1, len(ch_espd) - 2, 1):
                    p_abs = [abs(p - ch_espd[j - 1]) for p in ch_espd[j:j + 3]]
                    ch_espd[j] = ch_espd[j:j + 3][p_abs.index(min(p_abs))]
            if self.cal_fter[0] != 0:
                ch_data[0] = sorted(ch_data[:5])[2]
                for j in range(1, len(ch_data) - 2, 1):
                    p_abs = [abs(p - ch_data[j - 1]) for p in ch_data[j:j + 3]]
                    ch_data[j] = ch_data[j:j + 3][p_abs.index(min(p_abs))]
            if self.cal_fter[1] != 0:
                for j in range(1, len(ch_data)):
                    ch_data[j] = ch_data[j] * self.cal_fter[1] + ch_data[j - 1] * self.cal_fter[1]
            fifo_time, fifo_espd, fifo_data = [], [], []
            for t, e, d in zip(ch_time, ch_espd, ch_data):
                fifo_time.append(t)
                fifo_espd.append(e)
                fifo_data.append(d)
                if len(fifo_time) > fifo_cnt:
                    del fifo_time[0], fifo_espd[0], fifo_data[0]
                if len(fifo_espd) >= fifo_cnt and fifo_espd[0] >= max_e_spd and \
                        fifo_espd[1] < max_e_spd and fifo_espd[2] < max_e_spd and fifo_espd[-1] >= max_e_spd and \
                        max(fifo_espd) - min(fifo_espd) > (max_e_spd - min_e_spd) / 2:
                    espd_min_indx = -1
                    for i in range(len(fifo_espd) - 1, 1, -1):
                        if round(fifo_espd[i], 1) != round(fifo_espd[i - 1], 1) and fifo_espd[i] > 0.1:
                            espd_min_indx = i
                            break
                    if espd_min_indx <= 0 or espd_min_indx > len(fifo_espd) * 2 // 3:
                        continue
                    fifo_espd_temp = fifo_espd[:espd_min_indx]
                    if max(fifo_espd_temp) == min(fifo_espd_temp):
                        continue
                    fifo_espd_temp = [(e - min(fifo_espd_temp)) / (max(fifo_espd_temp) - min(fifo_espd_temp)) for e in fifo_espd_temp]
                    fifo_espd_temp = [(j / len(fifo_espd_temp) - 0) * -0.707 + (p - 0) * 0.707 + 0 for j, p in enumerate(fifo_espd_temp)]
                    espd_min_indx = fifo_espd_temp.index(min(fifo_espd_temp))
                    if fifo_data[espd_min_indx] > fifo_data[-1]:
                        fifo_data = [-1 * d for d in fifo_data]
                    fifo_data_cut = fifo_data[:espd_min_indx]
                    fifo_data_cut = [(d - min(fifo_data_cut)) / (max(fifo_data_cut) - min(fifo_data_cut)) for d in fifo_data_cut]
                    angle = math.atan((fifo_data_cut[-1] - fifo_data_cut[0]) / 1.0)
                    sin_angle, cos_angle = -math.sin(angle), +math.cos(angle)
                    fifo_data_cut = [idx / len(fifo_data_cut) * sin_angle + (fifo_data_cut[idx] - 0) * cos_angle + 0 for idx, d in enumerate(fifo_data_cut)]
                    data_min_indx = 0 + fifo_data_cut.index(min(fifo_data_cut))
                    pa_down_vals.append(fifo_time[data_min_indx] - fifo_time[1])
                    fifo_data_cut = fifo_data[espd_min_indx:]
                    fifo_data_cut = [(d - min(fifo_data_cut)) / (max(fifo_data_cut) - min(fifo_data_cut)) for d in fifo_data_cut]
                    angle = math.atan((fifo_data_cut[-1] - fifo_data_cut[0]) / 1.0)
                    sin_angle, cos_angle = -math.sin(angle), +math.cos(angle)
                    fifo_data_cut = [idx / len(fifo_data_cut) * sin_angle + (fifo_data_cut[idx] - 0) * cos_angle + 0 for idx, d in enumerate(fifo_data_cut)]
                    data_max_indx = espd_min_indx + fifo_data_cut.index(max(fifo_data_cut))
                    pa_up_vals.append(fifo_time[data_max_indx] - fifo_time[espd_min_indx])
        self.sys_pavl = (statistics.median(pa_up_vals) + statistics.median(pa_down_vals)) / 2 + self.oft_rest
        self.sys_pavl = 0 if self.sys_pavl < 0 else self.sys_pavl
        self.prtouch.print_msg('AUTO_APAX_PA', 'pa=%.3f, mid_up_pa=%.3f, mid_down_pa=%.3f' % (
            self.sys_pavl, statistics.median(pa_up_vals), statistics.median(pa_down_vals)))
        self.prtouch.print_msg('AUTO_APAX_UPAS', 'run_cnt=%d, up_cnt=%d, up_pas=%s' % (
            self.run_cont, len(pa_up_vals) - 1, str([str(round(v, 3)) for v in sorted(pa_up_vals)])))
        self.prtouch.print_msg('AUTO_APAX_DPAS', 'run_cnt=%d, down_cnt=%d, down_pas=%s' % (
            self.run_cont, len(pa_down_vals) - 1, str([str(round(v, 3)) for v in sorted(pa_down_vals)])))
        if idx_fila:
            self.pas_fila[idx_fila] = self.sys_pavl
        self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.sys_pavl)
        if gcmd.get_int('IS_SAVE', default=0):
            configfile = self.printer.lookup_object('configfile')
            configfile.set('prtouch default', 'sys_pavl', self.sys_pavl)
            self.prtouch.run_script_from_command('SAVE_CONFIG')

    cmd_TEST_APAX_help = 'Test the apax and save data!'

    def cmd_TEST_APAX(self, gcmd: GCodeCommand):
        run_type = gcmd.get_int('RUN_TYPE', default=0)
        run_cont = gcmd.get_int('RUN_CONT', default=1)
        cut_cont = gcmd.get_int('CUT_CONT', self.run_cont)
        if run_type == 0 or run_cont == 0:
            return
        pas = []
        for i in range(run_cont):
            self.prtouch.run_script_from_command('AUTO_APAX RUN_TYPE=%d CUT_CONT=%d' % (run_type, cut_cont))
            pas.append(self.printer.lookup_object('extruder').extruder_stepper.pressure_advance)
        self.prtouch.print_msg('TEST_APAX', 'pas=%s' % str(pas))


class PRTouchEndstopWrapper(MCU_endstop):
    def __init__(self, config: ConfigWrapper):
        self.printer = config.get_printer()
        self.config = config
        self.g28_adjz, self.g29_adjz, self.g28_temp, self.bak_zacc, self.bak_fans, self.pro_idxs, self.lst_temp, self.now_comp = 0, 0, 0, [], 0, [], 0, 0
        self.g28_nacc = False
        self.toolhead = None
        self.bed_mesh = None
        self.heater = None
        self.print_stats = None
        self.vir_sdcd = None
        self.probe = None
        phelper = None  # stock binds this local and never reads it
        self.g28_stat, self.pos_home, self.g29_stat, self.adj_matx, self.on_turb = False, None, False, None, False
        self.zmesh_calc_z, self.lst_mesh, self.bed_mesh_probe_finalize, self.heater_fan = None, None, None, None
        self.std_prfs = config.get_prefix_sections('prtouch')
        self.std_prfs = self.std_prfs[1] if len(self.std_prfs) > 1 else None
        self.z_full_movement_flag = False
        self.isCalibrateFlg = False
        self.g28_ing = False
        self.g28_nacc = False
        self.bed_mesh_save_file = None
        self.bed_mesh_save_file_conut = 0
        self.platform_board_status = False
        self.platform_det_status = False
        self.suspended_det_status = False
        self.start_print_temp = 0
        self.chamber_temp_now = 0
        self.comp_value = 0
        self.prtouch_state = {'on_turb': False, 'pres_state': True, 'pres_data': [], 'g28_nacc': False}
        self.ppins = self.printer.lookup_object('pins')
        pin_params = self.ppins.parse_pin(config.get('step_swap_pin'), True, True)
        MCU_endstop.__init__(self, pin_params['chip'], pin_params)
        self.step = PrtouchStep(config, self)
        self.pres = PrtouchPres(config, self)
        self.apax = PrtouchApax(config, self)
        self.webhooks = self.printer.lookup_object('webhooks')
        self.def_hmvz = config.getsection('bed_mesh').getfloat('horizontal_move_z', 5)
        self.rdy_sped = config.getsection('bed_mesh').getfloat('speed', default=100)
        self.pos_zoft = config.getfloat('z_offset', default=0.0, minval=-2.0, maxval=2.0)
        self.enable_bedmesh_offset = config.getboolean('enable_bedmesh_offset', default=False)
        self.enable_accu_g28 = config.getboolean('enable_accu_g28', default=True)
        self.msg_show = config.getboolean('prth_msg_show', default=False)
        self.dbg_ippt = config.get('prth_dbg_ippt', default=None)
        self.tri_zacc = config.getfloat('prth_tri_zacc', default=config.getsection('printer').getfloat('max_z_accel', 50) / 2, minval=1, maxval=1000)
        self.tmp_comp = config.getfloatlist('prth_tmp_comp', sep=',', default=(26, 300, 0, 0.135), count=4)
        self.nag_zend = config.get('prth_nag_zend', default=None)
        self.nag_zspd = config.getfloat('prth_nag_zspd', default=10, minval=1, maxval=50)
        self.nag_zpos = None if self.std_prfs is None else self.std_prfs.getfloat('prth_nag_zpos', default=None)
        self.min_fans = config.getfloat('prth_min_fans', default=None, minval=0.01, maxval=1.0)
        self.gas_calr = config.getfloat('prth_gas_calr', default=None, minval=0.001, maxval=10)
        self.err_trys = config.getint('prth_err_trys', default=8, minval=0, maxval=99999)
        self.err_rhld = config.getfloat('prth_err_rhld', default=1, minval=1.0, maxval=5.0)
        self.err_dead = config.getfloat('prth_err_dead', default=0.2, minval=-1.0, maxval=1.0)
        self.err_vari = config.getfloat('prth_err_vari', default=3, minval=0, maxval=10.0)
        self.max_chps = config.getint('prth_max_chps', default=None, minval=3, maxval=999)
        self.g2x_ahig = config.getfloat('prth_g28_ahig', default=1, minval=0.1, maxval=5.0)
        self.g28_prec = config.getfloat('prth_g28_prec', default=0.006, minval=0.001, maxval=0.1)
        self.accu_g28_retry_times = config.getint('accu_g28_retry_times', default=3, minval=1, maxval=10)
        self.g28_retry_times = config.getint('g28_retry_times', default=20, minval=1, maxval=50)
        self.g28_retry_zthr = config.getfloat('g28_retry_zthr', default=0.1, minval=0.001, maxval=1)
        self.g28_retry_okthr = config.getint('g28_retry_okthr', default=0, minval=0, maxval=20)
        self.clr_brush_pos = list(config.getfloatlist('prth_clr_brush_pos', default=[162, 378]))
        self.clr_probe_pos = list(config.getfloatlist('prth_clr_probe_pos', default=[185, 345]))
        self.clr_pose = list(config.getfloatlist('prth_clr_pose', default=[185, 355.5, 10]))
        self.clr_tnoz = config.getfloatlist('prth_clr_tnoz', default=[140, 180])
        self.clr_zpre = config.getfloat('prth_clr_zpre', default=-0.6, minval=-1, maxval=5)
        self.clr_rhld = config.getfloat('prth_clr_rhld', default=2, minval=1.0, maxval=5.0)
        self.clr_sped = config.getfloat('prtouch_clr_sped', default=200, minval=1, maxval=300)
        self.clr_cnt = config.getint('prtouch_clr_cnt', default=14, minval=1, maxval=50)
        self.def_hmvz_quick = config.getfloat('horizontal_move_z_quick', default=self.def_hmvz)
        self.regional_prtouch_switch = config.getboolean('regional_prtouch_switch', default=True)
        self.high_low_temp_leveling = config.getboolean('high_low_temp_leveling', default=False)
        self.quick_lift_speed = config.getfloat('quick_lift_speed', default=5.0, minval=1.0, maxval=100.0)
        self.temp_non_linaer_a = config.getfloat('temp_non_linaer_a', default=5.1e-06)
        self.temp_non_linaer_b = config.getfloat('temp_non_linaer_b', default=0.0)
        self.temp_non_linaer_c = config.getfloat('temp_non_linaer_c', default=0.017316)
        self.enable_not_linear_comp = config.getboolean('enable_not_linear_comp', default=True)
        self.cumulative_heating_time = config.getintlist('cumulative_heating_time', sep=',', default=None)
        self.temp_non_linaer_a_list = config.getfloatlist('temp_non_linaer_a_list', sep=',', default=None)
        self.temp_non_linaer_b_list = config.getfloatlist('temp_non_linaer_b_list', sep=',', default=None)
        self.temp_non_linaer_c_list = config.getfloatlist('temp_non_linaer_c_list', sep=',', default=None)
        self.slot_height_range = config.getfloatlist('slot_height_range', sep=',', default=(0.55, 2.2), count=2)
        self.platform_det_retry = config.getint('platform_det_retry', default=3, minval=0, maxval=20)
        self.slot_depth = config.getfloat('slot_depth', default=2.5, minval=0, maxval=3)
        self.slot_left_pos = config.getint('slot_left_pos', default=225, minval=0, maxval=350)
        self.slot_mid_pos = config.getint('slot_mid_pos', default=190, minval=0, maxval=225)
        self.elevated_chamber_temp = config.getboolean('elevated_chamber_temp', default=False)
        self.chamber_temp_comp_status = config.getboolean('chamber_temp_comp_status', default=False)
        self.chamber_temp_max = config.getfloat('chamber_temp_max', default=35.0, minval=0.0, maxval=50.0)
        self.chamber_comp_value = config.getfloat('chamber_comp_value', default=0.005, minval=0.005, maxval=0.02)
        self.chamber_comp_inc = config.getfloat('chamber_temp_max', default=1.0, minval=0.0, maxval=5.0)  # stock reads chamber_temp_max again
        self.reg_prtouch_percentage = config.getfloat('regional_prtouch_percentage', default=-1, minval=0.0, maxval=1.0)
        self.need_steady_regional = config.getfloat('need_steady_regional', default=0.0, minval=0.0, maxval=1.0)
        self.fall_comp_diagonal_value = config.getlist('bed_mesh_fall_comp_diagonal', default=None, sep=',')
        self.fall_comp_axis_value = config.getlist('bed_mesh_fall_comp_axis', default=None, sep=',')
        self.printer.register_event_handler('homing:homing_move_begin', self._handle_homing_move_begin)
        self.printer.register_event_handler('homing:homing_move_end', self._handle_homing_move_end)
        self.printer.register_event_handler('homing:home_rails_begin', self._handle_home_rails_begin)
        self.printer.register_event_handler('homing:home_rails_end', self._handle_home_rails_end)
        self.printer.register_event_handler('stepper_enable:motor_off', self._handle_motor_off)
        self.webhooks.register_endpoint('platform_board_state_get', self.platform_board_state_get)
        self.gcode = self.printer.lookup_object('gcode')
        self.gcode.register_command('SET_TEMP_NOT_LINEAR', self.cmd_SET_TEMP_NOT_LINEAR, desc=self.cmd_SET_TEMP_NOT_LINEAR_help)
        self.gcode.register_command('TEST_BED_MESH_CAL', self.cmd_TEST_BED_MESH_CAL, desc=self.cmd_TEST_BED_MESH_CAL_help)
        self.gcode.register_command('TEST_REPROBE', self.cmd_TEST_REPROBE, desc=self.cmd_TEST_REPROBE_help)
        self.gcode.register_command('TEST_SWAP', self.cmd_TEST_SWAP, desc=self.cmd_TEST_SWAP_help)
        self.gcode.register_command('NOZZLE_CLEAR', self.cmd_NOZZLE_CLEAR, desc=self.cmd_NOZZLE_CLEAR_help)
        self.gcode.register_command('SAFE_MOVE_Z', self.cmd_SAFE_MOVE_Z, desc=self.cmd_SAFE_MOVE_Z_help)
        self.gcode.register_command('TEST_PRTOUCH', self.cmd_TEST_PRTOUCH, desc=None)
        self.gcode.register_command('NEXT_HOMEZ_NACCU', self.cmd_NEXT_HOMEZ_NACCU, desc=self.cmd_NEXT_HOMEZ_NACCU_help)
        self.gcode.register_command('BED_MESH_CAL_LOOP', self.cmd_BED_MESH_CAL_LOOP, desc=self.cmd_BED_MESH_CAL_LOOP_help)
        self.gcode.register_command('PRTOUCH_PLATFORM_DET', self.cmd_PRTOUCH_PLATFORM_DET, desc=self.cmd_PRTOUCH_PLATFORM_DET_help)
        self.gcode.register_command('SET_CUMULATIVE_HEATING_TIME', self.cmd_SET_CUMULATIVE_HEATING_TIME, desc=None)
        if self.nag_zend:
            # One endstop per character of the pin string: stock iterates the string itself.
            self.nag_zend = [MCU_endstop(self.ppins.parse_pin(p, True, True)['chip'], self.ppins.parse_pin(p, True, True))
                             for p in self.nag_zend]
        if self.gas_calr:
            cal_fun = lambda x, y: math.e ** (-(x ** 2 + y ** 2) / (2 * self.gas_calr ** 2)) / (2 * math.pi * self.gas_calr ** 2)
            self.gas_calm = [[cal_fun(x, line) for x in [-1, 0, 1]] for line in [-1, 0, 1]]
            # Stock reads each entry after the total's comprehension rebound it to the kernel's last value.
            self.gas_calm = [[self.gas_calm[-1][-1] / sum([x for line in self.gas_calm for x in line]) for x in line]
                             for line in self.gas_calm]
        self.get_z_compensation_value = lambda pos: self.g29_adjz
        self.get_position_endstop = lambda: self.pos_zoft
        self.str_round = lambda x, n: ('' if '-' in '{:.2f}'.format(round(x, n)) else '+') + '{:.2f}'.format(round(x, n))
        self.printer.register_event_handler('klippy:ready', self.register_chamber_temp_comp)

    def _build_config(self):
        MCU_endstop._build_config(self)
        self.toolhead = self.printer.lookup_object('toolhead')
        self.bed_mesh = self.printer.lookup_object('bed_mesh')
        self.print_stats = self.printer.lookup_object('print_stats')
        self.probe = self.printer.lookup_object('probe', None)
        self.phelper = self.bed_mesh.bmc.probe_helper
        self.heater = self.printer.lookup_object('extruder').get_heater()
        self.heater_fan = [self.printer.objects[n] for n in self.printer.objects if n.startswith('heater_fan ')]
        self.heater_bed = self.printer.lookup_object('heater_bed').heater
        self.vir_sdcd = self.printer.lookup_object('virtual_sdcard', None)
        self.chamber_temp = self.printer.lookup_object('temperature_sensor chamber_temp') \
            if self.printer.objects.get('temperature_sensor chamber_temp') else None
        self.gcode.register_command('BED_MESH_CALIBRATE', None)
        self.gcode.register_command('BED_MESH_CALIBRATE', self.cmd_BED_MESH_CALIBRATE, desc=self.cmd_BED_MESH_CALIBRATE_help)
        self.gcode.register_command('BED_MESH_PROFILE', None)
        self.gcode.register_command('BED_MESH_PROFILE', self.cmd_BED_MESH_PROFILE, desc=self.cmd_BED_MESH_PROFILE_help)

    def _handle_homing_move_begin(self, hmove):
        self.print_msg('DEBUG', '_handle_homing_move_begin')

    def _handle_homing_move_end(self, hmove):
        self.print_msg('DEBUG', '_handle_homing_move_end')
        if self.z_full_movement_flag:
            pos = self.toolhead.get_position()
            rail_z = [r for r in self.toolhead.kin.rails if r.get_name() == 'stepper_z']
            position_min, position_max = rail_z[0].get_range()
            prozs, self.pro_idxs, bst_cnt = [], [], 0
            for i in range(self.g28_retry_times):
                self.toolhead.set_position(pos[:2] + [position_max, pos[3]], homing_axes=[2])
                gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                    'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
                prozs.append(self.probe.run_probe(gcode_cmd)[2] - (position_max - self.g2x_ahig))
                bst_cnt += 1 if len(self.pro_idxs) > 0 and self.pro_idxs[-1][2] <= (self.max_chps if self.max_chps else 0) else 0
                if len(prozs) > 3:
                    prozs.pop(0)
                avg = abs(sum(prozs) / len(prozs))
                can_brk = bst_cnt >= self.g28_retry_okthr and avg < self.g28_retry_zthr
                self.toolhead.set_position(pos[:2] + [0, pos[3]], homing_axes=[2])
                self.print_msg('DEBUG', '_handle_homing_move_end try reprobe:{} prozs:{} avg:{:.3f} g28_retry_zthr:{:.3f} bst_cnt:{}'.format(
                    i, [round(j, 4) for j in prozs], avg, self.g28_retry_zthr, bst_cnt), force=True)
                if can_brk:
                    self.toolhead.set_position(pos[:2] + [prozs[-1], pos[3]], homing_axes=[2])
                    break
                self.toolhead.manual_move([pos[0], pos[1]] + [self.g2x_ahig], self.probe.lift_speed)
                self.check_reise(i >= self.g28_retry_times - 1, 'G28_RETRY_TIMEOUT', PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT,
                                 vals=['G28 retry out of:{} times still error!!'.format(self.g28_retry_times)])

    def _handle_home_rails_begin(self, homing_state, rails):
        self.print_msg('DEBUG', '_handle_home_rails_begin')
        if 'stepper_z' not in [r.get_name() for r in rails]:
            return
        self.run_script_from_command('BED_MESH_CLEAR')
        self.toolhead.kin.rails[2].homing_speed = max(self.probe.speed, self.toolhead.kin.rails[2].homing_speed)
        self.toolhead.kin.rails[2].second_homing_speed = self.probe.speed
        self.toolhead.kin.rails[2].homing_retract_speed = self.probe.lift_speed
        self.toolhead.kin.rails[2].homing_retract_dist = self.g2x_ahig
        self.run_script_from_command('M106 S0')
        self.run_script_from_command('M106 P2 S0')
        self.disturb_ctl(True)
        self.check_reise(not self.cmd_TEST_SWAP(None), 'TEST_SWAP', PR_ERR_CODE_SWAP_PIN_DETECTI)
        self.g28_stat, self.g29_stat = True, False

    def _handle_home_rails_end(self, homing_state, rails):
        self.print_msg('DEBUG', '_handle_home_rails_end')
        if 'stepper_z' not in [r.get_name() for r in rails]:
            return
        self.pro_pots = None
        homing_state.adjust_pos['stepper_z'] = self.g28_adjz
        self.pos_home = self.toolhead.get_position()[:2]
        self.apax.pas_fila = {}

    def _handle_motor_off(self, print_time):
        self.adj_matx = None

    def multi_probe_begin(self):
        self.print_msg('DEBUG', 'multi_probe_begin')
        if self.g28_stat or self.g29_stat:
            return
        self.disturb_ctl(True)

    def probe_prepare(self, hmove):
        self.print_msg('DEBUG', 'probe_prepare')
        self.wait_moves()
        self.pres.cmd_start.send([
            self.pres.oid, self.pres.cfg_regs, self.pres.mcu.seconds_to_clock(self.pres.acq_tkms / 1000.0),
            int(self.pres.tri_fter[0]), int(self.pres.tri_fter[1] * 1000), int(self.pres.tri_fter[2] * 1000),
            self.pres.tri_hold[0], self.pres.tri_hold[1], self.pres.tri_hold[2], int(self.pres.ded_tkms)])
        self.step.cmd_start.send([self.step.oid, self.step.mcu.seconds_to_clock(self.step.acq_tkms / 1000.0)])

    def probe_finish(self, hmove):
        self.step.cmd_stop.send([self.step.oid])
        self.pres.cmd_stop.send([self.pres.oid, 1])
        pres_bst_indx, pres_bst_time, tri_time, buf_len = self.pres.get_bst_time()
        now_pos = self.toolhead.get_position()
        self.pro_idxs.append(now_pos[:2] + [buf_len - pres_bst_indx - 1])
        step_bst_indx, step_bst_time, tri_pose, bst_pose, bst_zoft = self.step.get_bst_zoft(pres_bst_time)
        self.print_msg('PROBE_PRES_INFO', 'pres_bst_indx=%d pres_bst_time=%.3f' % (pres_bst_indx, pres_bst_time))
        self.print_msg('PROBE_STEP_INFO', 'step_bst_indx=%d step_bst_time=%.3f tri_pose=%.3f bst_pose=%.3f bst_zoft=%.3f POS=[%.2f,%.2f,%.4f]' % (
            step_bst_indx, step_bst_time, tri_pose, bst_pose, bst_zoft, now_pos[0], now_pos[1], now_pos[2]))
        self.g28_adjz, self.g29_adjz = -bst_zoft, bst_zoft

    def probe_outlier_check(self, src_matx):
        def exten_matx(src_matx, row_lent, col_lent):
            m = [[v for v in row] for row in src_matx]
            m = [m[0]] + m + [m[-1]]
            m = [[r[0]] + r + [r[-1]] for r in m]
            diag = math.sqrt(row_lent ** 2 + col_lent ** 2)
            f = lambda x1, y1, x2, y2, x: round((y2 - y1) / (x2 - x1) * (x - x1) + y1, 2)
            for i in range(1, len(m) - 1):
                m[i][0] = f(0, m[i][2], row_lent, m[i][1], 2 * row_lent)
                m[i][-1] = f(0, m[i][-3], row_lent, m[i][-2], 2 * row_lent)
            for j in range(len(m[0])):
                m[0][j] = f(0, m[2][j], row_lent, m[1][j], 2 * col_lent)
                m[-1][j] = f(0, m[-3][j], row_lent, m[-2][j], 2 * col_lent)
            m[0][0] = f(0, m[2][2], diag, m[1][1], 2 * diag)
            m[-1][-1] = f(0, m[-3][-3], diag, m[-2][-2], 2 * diag)
            m[0][-1] = f(0, m[2][-3], diag, m[1][-2], 2 * diag)
            m[-1][0] = f(0, m[-3][2], diag, m[-2][1], 2 * diag)
            return m
        src_str = '\n'.join([','.join([self.str_round(l, 4) for l in line]) for line in src_matx])
        if self.bed_mesh_save_file is not None:
            time_str = datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S')
            self.bed_mesh_save_file.write(time_str + ',%d' % self.bed_mesh_save_file_conut + '\n')
            self.bed_mesh_save_file.write(src_str + '\n')
            self.bed_mesh_save_file_conut += 1
        pos_matx = [self.phelper.probe_points[i:i + len(src_matx[0])][::1 if math.floor(i / len(src_matx[0])) % 2 == 0 else -1]
                    for i in range(0, len(self.phelper.probe_points), len(src_matx[0]))]
        if self.err_trys > 0:
            old_hold = [v for v in self.pres.tri_hold]
            for try_idx in range(self.err_trys):
                self.pres.tri_hold = [int(v * (self.err_rhld + (self.err_rhld - 1.0) * (try_idx / self.err_trys))) for v in old_hold]
                ext_matx = exten_matx(src_matx, pos_matx[0][1][0] - pos_matx[0][0][0], pos_matx[1][0][1] - pos_matx[0][0][1])
                ext_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ext_matx])
                ftr_matx = []
                for i, row in enumerate(ext_matx[1:-1]):
                    ftr_matx.append([])
                    for j, col in enumerate(row[1:-1]):
                        tmp_matx = [ext_matx[m][n] for m in range(1 + i - 1, 1 + i + 2) for n in range(1 + j - 1, 1 + j + 2)]
                        ftr_matx[-1].append(round(sorted(tmp_matx)[4], 2))
                ftr_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ftr_matx])
                dif_matx = [[round(s - o, 2) for s, o in zip(line_src, line_ftr)] for line_src, line_ftr in zip(src_matx, ftr_matx)]
                dif_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in dif_matx])
                cld_list = [(y, x, v) for y, line in enumerate(dif_matx) for x, v in enumerate(line)]
                std_list = [round(v, 2) for y, line in enumerate(dif_matx) for x, v in enumerate(line)]
                std_mean = sum(std_list) / len(std_list)
                variance = (sum((g - std_mean) ** 2 for g in std_list) / len(std_list)) ** 0.5
                up_err, down_err = max(+self.err_dead, std_mean + self.err_vari * variance), min(-self.err_dead, std_mean - self.err_vari * variance)
                err_points = [(xyv[0], xyv[1], src_matx[xyv[0]][xyv[1]]) for xyv in cld_list if xyv[2] < down_err or xyv[2] > up_err]
                err_str = 'up_err=%.2f, down_err=%.2f, err_point=%s' % (up_err, down_err, str(err_points))
                if len(err_points) == 0:
                    self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.phelper.lift_speed)
                    break
                if len(err_points) > 0:
                    old_mesh = self.bed_mesh.get_mesh()
                    self.bed_mesh.set_mesh(None)
                    for pt in err_points:
                        probe_pos = pos_matx[pt[0]][pt[1]]
                        self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
                        self.gcode_move([probe_pos[0], probe_pos[1]], self.phelper.speed)
                        prozs, self.pro_idxs, bst_cnt = [], [], 0
                        for pos in [[-0.25, 0.25], [0.25, 0.25], [0.25, -0.25], [-0.25, -0.25], [0, 0]]:
                            gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                                'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
                            probe_z = self.probe.run_probe(gcode_cmd)[2]
                            prozs.append(probe_z)
                            bst_cnt += 1 if len(self.pro_idxs) > 0 and self.pro_idxs[-1][2] <= (self.max_chps if self.max_chps else 0) else 0
                            can_brk = bst_cnt >= 3 or len(prozs) == 5
                            self.gcode_move([probe_pos[0] + (0 if can_brk else pos[0]), probe_pos[1] + (0 if can_brk else pos[1])]
                                            + [self.def_hmvz if can_brk else probe_z + self.g2x_ahig], self.probe.lift_speed)
                            if can_brk:
                                break
                        bst_zps = [prozs[idx] for idx in [idx for idx, v in enumerate([xyv[2] for xyv in self.pro_idxs]) if v < self.max_chps]]
                        bst_z = sum(prozs) / len(prozs) if len(bst_zps) == 0 else (
                            sum(bst_zps) / len(bst_zps) if len(bst_zps) < 3 else statistics.median(bst_zps))
                        self.print_msg('G29_RE_CHECK', msg='try=%d, pos=%s, old_z=%.3f, new_z=%.3f, Pro_zs=[%s], Pro_idxs=[%s]' % (
                            try_idx, str(probe_pos), src_matx[pt[0]][pt[1]], bst_z, ','.join([str(round(v, 3)) for v in prozs]),
                            ','.join([str(xyv[2]) for xyv in self.pro_idxs])), force=True)
                        src_matx[pt[0]][pt[1]] = round(bst_z, 3)
                    self.bed_mesh.set_mesh(old_mesh)
                aft_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in src_matx])
                self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.phelper.lift_speed)
                self.print_msg('RE_POINT_MESH', '\nTRY=%d\nSRC_MATX=\n%s\n\nEXT_MATX==\n%s\n\nFTR_MATX=\n%s\n\nDIF_MATX=\n%s\n\nERR_STR=\n%s\n\nAFT_MATX=\n%s\n\n' % (
                    try_idx, src_str, ext_str, ftr_str, dif_str, err_str, aft_str))
            self.pres.tri_hold = [v for v in old_hold]
        if self.gas_calr is not None:
            gas_cal = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in self.gas_calm])
            ext_matx = exten_matx(src_matx, pos_matx[0][1][0] - pos_matx[0][0][0], pos_matx[1][0][1] - pos_matx[0][0][1])
            ext_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ext_matx])
            out_matx = []
            for i, row in enumerate(ext_matx[:-2]):
                out_matx.append([])
                for x in range(len(row) - 2):
                    out_matx[-1].append(round(sum([[l[x:x + 3] for l in ext_matx[i:i + 3]][m][n] * self.gas_calm[m][n] for m in range(3) for n in range(3)]), 3))
            gas_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in out_matx])
            dif_matx = [[round(s - o, 2) for s, o in zip(line_src, line_out)] for line_src, line_out in zip(src_matx, out_matx)]
            dif_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in dif_matx])
            src_matx = out_matx
            self.print_msg('FTR_GAUSS_MESH', '\nGAS_CAL=\n%s\n\nSRC_MATX=\n%s\n\nEXT_MATX=\n%s\n\nGAS_MATX=\n%s\n\nERR_MATX=\n%s\n\n' % (
                gas_cal, src_str, ext_str, gas_str, dif_str))
        return src_matx

    def multi_probe_end(self):
        self.print_msg('DEBUG', 'multi_probe_end')
        if self.g28_stat:
            self.g28_ing = True
            self.g28_temp, self.lst_temp, self.now_comp, self.g28_stat = self.heater.smoothed_temp, 0, 0, False
            if self.g28_nacc:
                self.prec_get_zeor_z()
                self.g28_nacc = False
                self.prtouch_state['g28_nacc'] = self.g28_nacc
            self.g28_ing = False
            self.disturb_ctl(False)
            if not self.bed_mesh.get_mesh() and self.bed_mesh.pmgr.profiles.get('default', None):
                self.run_script_from_command('BED_MESH_PROFILE LOAD="default"')
        elif self.g29_stat and self.bed_mesh.z_mesh is not None:
            src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
            ent_src_matx = self.probe_outlier_check(src_matx)
            self.bed_mesh.z_mesh.build_mesh(ent_src_matx)
            self.bed_mesh.set_mesh(self.bed_mesh.z_mesh)
            self.bed_mesh.save_profile('default')
        elif not (self.g28_ing or self.isCalibrateFlg):
            self.disturb_ctl(False)
        self.g29_stat = False

    def disturb_ctl(self, is_set: bool):
        if is_set and not self.on_turb:
            self.on_turb = True
            self.prtouch_state['on_turb'] = self.on_turb
            if self.min_fans and len(self.heater_fan) > 0:
                self.bak_fans = self.heater_fan[0].fan_speed
                self.heater_fan[0].fan_speed = self.min_fans
                self.print_msg('DISTUURB_CTL', 'SET_FANS=%.2f bak_fans=%.2f' % (self.min_fans, self.bak_fans))
                self.delay_s(2.0)
        elif not is_set and self.on_turb:
            if len(self.heater_fan) > 0 and self.min_fans:
                self.heater_fan[0].fan_speed = self.bak_fans
            self.on_turb = False
            self.prtouch_state['on_turb'] = self.on_turb

    def register_chamber_temp_comp(self):
        reactor = self.printer.get_reactor()
        self._chamber_comp_do_query_timer = reactor.register_timer(self._handle_check_chamber_temp_comp)
        reactor.update_timer(self._chamber_comp_do_query_timer, reactor.NOW)

    def _handle_check_chamber_temp_comp(self, eventtime):
        if self.chamber_temp_comp_status is True and self.chamber_temp is not None:
            self.chamber_temp_now = self.chamber_temp.get_temp(eventtime)
            if self.print_stats.state == 'printing' and self.chamber_temp_now[0] >= self.chamber_temp_max:
                if self.chamber_temp_now[0] - self.start_print_temp >= self.chamber_comp_inc and self.start_print_temp >= 27:
                    if self.start_print_temp <= self.chamber_temp_max:
                        self.start_print_temp = self.chamber_temp_max + self.chamber_comp_inc
                    else:
                        self.start_print_temp = self.start_print_temp + self.chamber_comp_inc
                    self.run_script_from_command('SET_GCODE_OFFSET Z_ADJUST=%f MOVE=1' % self.chamber_comp_value)
        return eventtime + 1.0

    def get_status(self, eventtime):
        return copy.deepcopy(self.prtouch_state)

    def unzip_data(self, data, signed: bool = True):
        data_len = data[0]
        ptr_bufs = math.ceil(data_len / 4) + 1
        idx_data = ptr_bufs
        datas = []
        for i in range(data_len):
            oft_tile = i // 4 + 1
            v_len = ((data[ptr_bufs - oft_tile] >> ((i % 4) * 2)) & 3) + 1
            datas.append(int.from_bytes(data[idx_data:idx_data + v_len], byteorder='little', signed=True))
            if len(datas) > 1:
                datas[-1] += datas[-2]
            idx_data += v_len
        if not signed:
            datas = [int('00' + bin(d & 0xFFFFFFFF)[2:], 2) for d in datas]
        return data_len, datas

    def get_temperature_compensate(self, noz_temp):
        noz_comp = (self.tmp_comp[3] - self.tmp_comp[2]) * (noz_temp - self.tmp_comp[0]) / (self.tmp_comp[1] - self.tmp_comp[0]) + self.tmp_comp[2]
        return max(self.tmp_comp[2], min(noz_comp, self.tmp_comp[3]))

    def get_temp_compensate(self, noz_temp, start_temp):
        noz_comp = self.temp_non_linaer_a * (noz_temp - start_temp) ** 2 + self.temp_non_linaer_b * (noz_temp - start_temp) + self.temp_non_linaer_c
        if noz_temp <= start_temp:
            return 0
        return max(0, min(noz_comp, 0.181))

    def run_script_from_command(self, cmd_line, showlog=True):
        if showlog:
            self.print_msg('GCODE', cmd_line)
        self.gcode.run_script_from_command(cmd_line)

    def delay_s(self, delay_s):
        reactor = self.printer.get_reactor()
        eventtime = reactor.monotonic()
        if not self.printer.is_shutdown():
            self.toolhead.get_last_move_time()
            eventtime = reactor.pause(eventtime + delay_s)

    def print_msg(self, title, msg, force=False):
        logging.info('[%s] %s', title, msg)
        if self.msg_show or force:
            if 'CHART' not in title:
                self.gcode.respond_info('[' + title + ']' + msg)
            if self.dbg_ippt:
                ss = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                ss.sendto((title + '$' + time.strftime('%H:%M:%S') + '$' + msg + '\n').encode(), (self.dbg_ippt, 21021))
                ss.close()

    def check_reise(self, ck: bool, title: 'str', err_code: 'dict', vals: 'list' = []):
        if not ck:
            return
        self.disturb_ctl(False)
        err_code['msg'] = 'Shutdown due to ' + err_code['msg']
        err_code['values'] = vals
        self.print_msg(title, str(err_code), True)
        raise self.printer.command_error(str(err_code))

    def wait_moves(self):
        self.delay_s(0.1)
        while True:
            params = self.step.cmd_cnt.send([self.step.oid])
            if params['cnt_x'] == 0 and params['cnt_y'] == 0 and params['cnt_z'] == 0:
                break
            self.delay_s(0.025)

    def gcode_move(self, pos, speed, wait=True, showlog=True):
        gcmd = 'G1'
        for n, v in zip(['X', 'Y', 'Z', 'E'], pos):
            gcmd += ' %s%.2f' % (n, v)
        gcmd += ' F%.2f' % (speed * 60)
        if showlog:
            self.print_msg('PRTOUCH_MOVE', 'Start Move, gcmd=' + gcmd)
        self.run_script_from_command(gcmd, showlog=showlog)
        if wait:
            self.wait_moves()

    def calc_z(self, x, y):
        z = self.zmesh_calc_z(x, y)
        if self.print_stats and self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
            return z
        if self.heater.target_temp != self.lst_temp:
            if self.enable_not_linear_comp:
                self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
            else:
                self.now_comp = self.get_temperature_compensate(self.heater.target_temp) - self.get_temperature_compensate(self.g28_temp)
            self.now_comp = max(0, min(self.now_comp, 0.2))
            self.lst_temp = self.heater.target_temp
        return z + self.now_comp

    def get_z_now_comp(self):
        if self.print_stats and self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
            return 0.0
        if self.heater.target_temp != self.lst_temp:
            if self.enable_not_linear_comp:
                self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
            else:
                self.now_comp = self.get_temperature_compensate(self.heater.target_temp) - self.get_temperature_compensate(self.g28_temp)
            self.now_comp = max(0, min(self.now_comp, 0.2))
            self.lst_temp = self.heater.target_temp
            self.print_msg('WHY_DEBUG', 'get_z_now_comp now_comp:{:.3f} target_temp:{:.2f} G28_temp:{:.2f}'.format(
                self.now_comp, self.heater.target_temp, self.g28_temp))
        return self.now_comp

    def prec_get_zeor_z(self, max_try=5):
        if not self.enable_accu_g28:
            return 0
        nps, last_msg = self.pos_home, []
        self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
        self.gcode_move(nps[:2] + [self.def_hmvz], self.rdy_sped)
        self.g28_temp, self.lst_temp, self.now_comp = self.heater.smoothed_temp, 0, 0
        for Retry in range(self.accu_g28_retry_times):
            for loop in range(max_try):
                prozs, self.pro_idxs = [], []
                for idx, pos in enumerate([[-0.25, 0], [0.25, 0], [0, 0]]):
                    gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                        'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
                    probe_z = self.probe.run_probe(gcode_cmd)[2]
                    prozs.append(probe_z)
                    self.gcode_move([nps[0] + (pos[0] if idx == 2 else 0), nps[1] + (pos[1] if idx == 2 else 0)]
                                    + [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig], self.probe.lift_speed)
                bst_zps = [prozs[i] for i in [i for i, v in enumerate([v[2] for v in self.pro_idxs]) if v < self.max_chps]]
                bst_z = sum(prozs) / len(prozs) if len(bst_zps) == 0 else (
                    sum(bst_zps) / len(bst_zps) if len(bst_zps) < 3 else statistics.median(bst_zps))
                last_msg.append('bst_z=%.3f bst_zps=[%s] pro_zs=[%s] pro_idxs=[%s]' % (
                    bst_z, ','.join([str(round(v, 3)) for v in bst_zps]), ','.join([str(round(v, 3)) for v in prozs]),
                    ','.join([str(v[2]) for v in self.pro_idxs])))
                pos = self.toolhead.get_position()
                self.toolhead.set_position(pos[:2] + [pos[2] - bst_z, pos[3]], homing_axes=[2])
                self.print_msg('G28_RE_CHECK', msg='\nTry Times=%d\n' % (Retry * max_try + loop + 1) + '\n'.join(last_msg), force=True)
                if len(bst_zps) > 0 and abs(bst_z) <= self.g28_prec:
                    break
            if not loop >= max_try - 1:
                return
            self.check_reise(Retry >= self.accu_g28_retry_times - 1, 'G28_RETRY_TIMEOUT', PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT,
                             vals=['ACCURACY G28 retry out of:{} times still error!!'.format(self.g28_retry_times)])
            self.run_script_from_command('NOZZLE_CLEAR HOT_MIN_TEMP=%.2f' % self.g28_temp)
            self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
            self.gcode_move(nps[:2] + [self.def_hmvz], self.rdy_sped)

    cmd_SET_TEMP_NOT_LINEAR_help = 'set temp not linear'

    def cmd_SET_TEMP_NOT_LINEAR(self, gcmd: GCodeCommand):
        not_linear_a = gcmd.get_float('A', default=5.1e-06)
        not_linear_b = gcmd.get_float('B', default=0.0)
        not_linear_c = gcmd.get_float('C', default=0.017316)
        comp_z = gcmd.get_float('COMP_Z', default=0)
        self.print_msg('WHY_DEBUG', 'not_linear_a:{:.6f} not_linear_b:{:.6f} not_linear_c:{:.6f} comp_z:{:.3f}'.format(
            not_linear_a, not_linear_b, not_linear_c, comp_z))
        if comp_z == 0:
            self.temp_non_linaer_a = not_linear_a
            self.temp_non_linaer_b = not_linear_b
            self.temp_non_linaer_c = not_linear_c
            self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
            self.now_comp = max(0, min(self.now_comp, 0.2))
        else:
            self.now_comp = comp_z
        self.lst_temp = self.heater.target_temp
        self.print_msg('WHY_DEBUG', 'get_z_now_comp now_comp:{:.3f} target_temp:{:.2f} G28_temp:{:.2f}'.format(
            self.now_comp, self.heater.target_temp, self.g28_temp))

    cmd_TEST_BED_MESH_CAL_help = 'Test bed mesh calibration'

    def cmd_TEST_BED_MESH_CAL(self, gcmd: GCodeCommand):
        run = gcmd.get_int('RUN', default=0)
        if run == 1:
            if self.bed_mesh_save_file is not None:
                self.bed_mesh_save_file_conut = 0
                return
            file_path = os.path.join(os.getcwd(), 'bed_mesh_data')
            if not os.path.exists(file_path):
                os.mkdir(file_path)
            profile_str = ''
            profile_str += '%dC_' % int(self.heater.smoothed_temp)
            file_path = os.path.join(file_path, profile_str + datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + 'bed_mesh_data.csv')
            self.bed_mesh_save_file = open(file_path, 'w')
        else:
            if self.bed_mesh_save_file is not None:
                self.bed_mesh_save_file.close()
                self.bed_mesh_save_file = None
                self.bed_mesh_save_file_conut = 0

    cmd_TEST_REPROBE_help = 'Test after toolhead move xy,g28 z reprobe accuracy'

    def cmd_TEST_REPROBE(self, gcmd: GCodeCommand):
        self.run_script_from_command('G28')
        self.run_script_from_command('BED_MESH_CLEAR')
        loopcnt = gcmd.get_int('C', default=1)
        move_xy_flag = gcmd.get_int('XY', default=1)
        move_z_flag = gcmd.get_int('Z', default=1)
        RETRACT_DIST = gcmd.get_float('RDIST', 5)
        home_pos = self.toolhead.get_position()
        home_pos[2] = 5
        file_path = os.path.join(os.getcwd(), 'home_probedata')
        if not os.path.exists(file_path):
            os.mkdir(file_path)
        profile_str = ''
        profile_str += '%dC_' % int(self.heater.smoothed_temp)
        if move_xy_flag == 1:
            profile_str += 'XY_'
        if move_z_flag == 1:
            profile_str += 'Z_'
        file_path = os.path.join(file_path, profile_str + datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + 'probedata.csv')
        save_file = open(file_path, 'w')
        save_file.write('timestamp,max_value,min_value,range_value,avg_value,median,sigma,positions,Z_data\n')
        self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only(),
                        self.toolhead.square_corner_velocity, self.toolhead.kin.get_max_z_velocity(), self.toolhead.kin.get_max_z_accel()]
        cfg_printer = self.config.getsection('printer')
        self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            cfg_printer.getfloat('max_accel', default=self.toolhead.get_max_accel()),
            cfg_printer.getfloat('max_accel_to_decel', default=self.toolhead.get_max_accel()),
            cfg_printer.getfloat('max_velocity', default=self.toolhead.get_max_velocity_only()),
            cfg_printer.getfloat('square_corner_velocity', default=self.toolhead.square_corner_velocity)))
        self.toolhead.kin.set_max_z_accel(self.tri_zacc)
        self.toolhead.kin.set_max_z_velocity(cfg_printer.getfloat('max_z_velocity', default=self.toolhead.kin.get_max_z_velocity()))
        self.run_script_from_command('G1 X{:.2f} Y{:.2f} Z{:.2f} F1800'.format(home_pos[0], home_pos[1], home_pos[2]))
        self.run_script_from_command('M400')
        for cnt in range(loopcnt):
            gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                'PROBE_SPEED': '%.3f' % self.probe.speed, 'SAMPLE_RETRACT_DIST': '{}'.format(RETRACT_DIST), 'SAMPLES': '10'})
            max_value, min_value, range_value, avg_value, median, sigma, positions = self.probe.cmd_PROBE_ACCURACY(gcode_cmd)
            time_str = datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S')
            write_srt = '{},{:.4f},{:.4f},{:.4f},{:.4f},{:.4f},{:.4f},[x:{:.2f} y:{:.2f}],'.format(
                time_str, max_value, min_value, range_value, avg_value, median, sigma, positions[0][0], positions[0][1])
            z_data_str = ', '.join(map(str, [round(p[2], 4) for p in positions]))
            write_srt += z_data_str
            save_file.write(write_srt + '\n')
            if move_xy_flag == 1:
                self.run_script_from_command('G1 X10 Y10 F18000')
                self.run_script_from_command('G1 X300 Y10 F18000')
                self.run_script_from_command('G1 X300 Y300 F18000')
                self.run_script_from_command('G1 X10 Y300 F18000')
            if move_z_flag == 1:
                self.run_script_from_command('G1 Z200 F1800')
            if move_z_flag == 1 or move_xy_flag == 1:
                self.run_script_from_command('G1 X{:.2f} Y{:.2f} Z{:.2f} F1800'.format(home_pos[0], home_pos[1], home_pos[2]))
            self.run_script_from_command('M400')
        self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.bak_acc[3]))
        self.toolhead.kin.set_max_z_velocity(self.bak_acc[4])
        self.toolhead.kin.set_max_z_accel(self.bak_acc[5])
        save_file.close()

    cmd_TEST_SWAP_help = 'Test The Swap Pin.'

    def cmd_TEST_SWAP(self, gcmd: GCodeCommand):
        parms = self.pres.cmd_stop.send([self.pres.oid, 0])
        pres_ver = parms['expar1']
        parms = self.step.cmd_stop.send([self.step.oid])
        sta0, step_ver = parms['expar0'], parms['expar1']
        parms = self.pres.cmd_stop.send([self.pres.oid, 1])
        parms = self.step.cmd_stop.send([self.step.oid])
        sta1 = parms['expar0']
        res = sta0 == 0 and sta1 == 1
        self.print_msg('TEST_SWAP', 'PY_VER=%d, PRES_VER=%d, STEP_VER=%d\n' % (PRTOUCH_V3_VERSION, pres_ver, step_ver) + (
            '---Swap Test Success---' if res else '!!!Swap Test ERROR!!!'), force=True)
        return res

    def platform_board_state_get(self, web_request):
        self.gcode.run_script('PRTOUCH_PLATFORM_DET')
        response = {'platform_det_status': self.platform_det_status, 'platform_board_status': self.platform_board_status}
        web_request.send(response)

    def get_suspended_det_status(self):
        return self.suspended_det_status

    cmd_PRTOUCH_PLATFORM_DET_help = 'Use Prtouch to probe the platform panel'

    def cmd_PRTOUCH_PLATFORM_DET(self, gcmd):
        self.run_script_from_command('G28 Z')
        self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only()]
        left_pos = [self.slot_left_pos + 2, self.clr_probe_pos[1], self.def_hmvz, 0]
        bak_mesh_z = self.bed_mesh.get_mesh()
        if bak_mesh_z is not None:
            self.run_script_from_command('BED_MESH_CLEAR')
        self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.run_script_from_command('M106 S0')
        self.run_script_from_command('M106 P2 S0')
        self.run_script_from_command('BOX_NOZZLE_CLEAN')
        self.run_script_from_command('G28 Z')
        self.run_script_from_command('SET_LIMITS')
        self.isCalibrateFlg = True
        for idxs in range(self.platform_det_retry):
            prozs_bed, prozs_bed_idxs, prozs_slot, prozs_slot_idxs = [], [], [], []
            gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.speed, 'SAMPLES': '1'})
            self.gcode_move(left_pos[:2] + [self.def_hmvz], self.rdy_sped)
            for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
                probe_z = self.probe.run_probe(gcode_cmd)[2]
                prozs_bed.append(probe_z)
                prozs_bed_idxs.append(self.pro_idxs[-1][2])
                self.gcode_move([left_pos[0] + pos[0], left_pos[1] + pos[1]] +
                                [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig * 5], self.probe.lift_speed * 2)
            bed_z_mid = statistics.median(prozs_bed)
            self.suspended_det_status = True
            gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.speed, 'SAMPLES': '1',
                'ZMAX_DIST': '%f' % (self.def_hmvz + self.slot_depth - bed_z_mid)})
            logging.info('[PRTOUCH_PLATFORM_DET] ZMAX_DIST is %s', self.def_hmvz + self.slot_depth - bed_z_mid)
            self.gcode_move([self.slot_mid_pos, self.clr_pose[1]], self.rdy_sped)
            for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
                probe_z = self.probe.run_probe(gcode_cmd)[2]
                prozs_slot.append(probe_z)
                prozs_slot_idxs.append(self.pro_idxs[-1][2])
                self.gcode_move([self.slot_mid_pos + pos[0], self.clr_pose[1] + pos[1]] + [self.def_hmvz], self.probe.lift_speed * 2)
            logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed is %s prozs_slot is %s', prozs_bed, prozs_slot)
            logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed_idxs is %s prozs_slot_idxs is %s', prozs_bed_idxs, prozs_slot_idxs)
            self.suspended_det_status = False
            slot_z_mid = statistics.median(prozs_slot)
            if bed_z_mid - slot_z_mid < self.slot_height_range[0]:
                self.platform_det_status = self.platform_board_status = True
                break
            elif bed_z_mid - slot_z_mid > self.slot_height_range[1]:
                self.platform_det_status = True
                self.platform_board_status = False
                break
        self.print_msg('PRTOUCH_PLATFORM_DET', 'Detection status is %s' % self.platform_det_status)
        self.print_msg('PRTOUCH_PLATFORM_DET', 'The platform board is %s ' % self.platform_board_status)
        self.isCalibrateFlg = False
        self.disturb_ctl(False)
        self.run_script_from_command(
            'SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
                self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.toolhead.square_corner_velocity))
        self.run_script_from_command('M104 S0')

    cmd_NOZZLE_CLEAR_help = 'Clear the nozzle on bed.'

    def cmd_NOZZLE_CLEAR(self, gcmd):
        min_temp = gcmd.get_float('HOT_MIN_TEMP', self.clr_tnoz[0])
        max_temp = gcmd.get_float('HOT_MAX_TEMP', self.clr_tnoz[1])
        COUNT = gcmd.get_int('COUNT', default=0)
        self.gcode.respond_info('[NOZZLE_CLEAR] START NOZZLE_CLEAR COUNT:{}'.format(COUNT))
        self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only()]
        random_float = random.uniform(-10, 10)
        left_pos = [self.clr_probe_pos[0] + random_float, self.clr_probe_pos[1], self.def_hmvz, 0]
        ck_g28xy = self.toolhead.kin.limits
        self.check_reise(ck_g28xy[0][0] > ck_g28xy[0][1] or ck_g28xy[1][0] > ck_g28xy[1][1] or ck_g28xy[2][0] > ck_g28xy[2][1],
                         'PR_ERR_CODE_NEED_RESET_XYZ', PR_ERR_CODE_NEED_RESET_XYZ,
                         ['X_nohome:{} Y_nohome:{} Z_nohome:{}'.format(ck_g28xy[0][0] > ck_g28xy[0][1], ck_g28xy[1][0] > ck_g28xy[1][1],
                                                                       ck_g28xy[2][0] > ck_g28xy[2][1])])
        bak_mesh_z = self.bed_mesh.get_mesh()
        if bak_mesh_z is not None:
            self.run_script_from_command('BED_MESH_CLEAR')
        if self.heater.smoothed_temp >= max_temp:
            self.run_script_from_command('M106 S255')
            self.run_script_from_command('M106 P2 S255')
        else:
            self.run_script_from_command('M106 S0')
            self.run_script_from_command('M106 P2 S0')
        self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.run_script_from_command('M104 S%d' % max_temp)
        self.run_script_from_command('TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d' % (max_temp - 5, max_temp + 5))
        self.run_script_from_command('M106 S0')
        self.run_script_from_command('M106 P2 S0')
        self.run_script_from_command('BOX_NOZZLE_CLEAN')
        self.run_script_from_command('SET_LIMITS')
        prozs = []
        gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
            'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
        old_hold = [v for v in self.pres.tri_hold]
        self.pres.tri_hold = [int(v * self.clr_rhld) for v in self.pres.tri_hold]
        self.isCalibrateFlg = True
        self.gcode_move(left_pos[:2] + [self.def_hmvz], self.rdy_sped)
        for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
            probe_z = self.probe.run_probe(gcode_cmd)[2]
            prozs.append(probe_z)
            self.gcode_move([left_pos[0] + pos[0], left_pos[1] + pos[1]] + [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig * 2],
                            self.probe.lift_speed * 2)
        self.isCalibrateFlg = False
        self.disturb_ctl(False)
        left_pos[2] = sum(prozs) / len(prozs)
        self.pres.tri_hold = [v for v in old_hold]
        clr_pos = [self.clr_pose[0], self.clr_pose[1], left_pos[2]]
        self.gcode_move([clr_pos[0], clr_pos[1]], self.rdy_sped)
        self.gcode_move([clr_pos[0], clr_pos[1], clr_pos[2] + self.clr_zpre], self.rdy_sped)
        self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=30000')
        clr_dis = self.clr_pose[2]
        for i in range(1, self.clr_cnt, 1):
            des_xy = [clr_pos[0] + clr_dis, clr_pos[1]] if i % 2 == 0 else [clr_pos[0], clr_pos[1]]
            des_z = clr_pos[2]
            self.gcode_move(des_xy + [des_z + self.clr_zpre], self.clr_sped, wait=False, showlog=False)
        self.run_script_from_command('M106 S127')
        self.run_script_from_command('M106 P2 S255')
        self.run_script_from_command('M109 S%d' % (max_temp - 10))
        self.gcode_move([clr_pos[0], clr_pos[1], self.def_hmvz], self.rdy_sped, wait=False, showlog=False)
        self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.run_script_from_command('SET_LIMITS')
        YStep = 8 / self.clr_cnt
        for i in range(self.clr_cnt):
            if i % 2 == 0:
                self.gcode_move([self.clr_brush_pos[0] - 5, self.clr_brush_pos[1] - i * YStep], self.clr_sped, wait=False, showlog=False)
            else:
                self.gcode_move([self.clr_brush_pos[0] + 5, self.clr_brush_pos[1] - i * (8 / self.clr_cnt)], self.clr_sped, wait=False, showlog=False)
        for i in range(1, self.clr_cnt, 1):
            des_xy = [clr_pos[0] + clr_dis + 5, clr_pos[1]] if i % 2 == 0 else [clr_pos[0] + clr_dis * 2, clr_pos[1]]
            des_z = clr_pos[2]
            self.gcode_move(des_xy + [des_z + self.clr_zpre], self.clr_sped, wait=False, showlog=False)
        self.run_script_from_command('M109 S%d' % min_temp)
        self.run_script_from_command('M106 S0')
        self.run_script_from_command('M106 P2 S0')
        self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
        self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.toolhead.square_corner_velocity))
        self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
        self.run_script_from_command('BOX_NOZZLE_CLEAN')
        self.run_script_from_command('RESTORE_LIMITS')
        if bak_mesh_z is not None:
            self.run_script_from_command('BED_MESH_PROFILE LOAD="default"')
        self.print_msg('NOZZLE_CLEAR', 'FINISH NOZZLE_CLEAR')

    cmd_SAFE_MOVE_Z_help = 'Safe measurement and can be stopped at any time.'

    def cmd_SAFE_MOVE_Z(self, gcmd: GCodeCommand):
        run_sta = gcmd.get_int('STA', default=0)
        run_dis = gcmd.get_float('DIS', default=10)
        run_spd = gcmd.get_float('SPD', default=5.0)
        run_rdo = gcmd.get_float('RDO', default=1.0)
        if run_sta:
            self.run_script_from_command('M106 S0')
            self.run_script_from_command('M106 P2 S0')

            def syn_probe(eventtime):
                with self.gcode.get_mutex():
                    if hasattr(self.vir_sdcd, 'run_dis'):
                        self.vir_sdcd.run_dis = 0
                    start_pos = self.toolhead.get_position()
                    probe = self.printer.lookup_object('probe', None)
                    limits = self.toolhead.kin.limits
                    if limits[0][0] > limits[0][1] or limits[1][0] > limits[1][1]:
                        self.print_msg('ERROR', 'cmd_SAFE_MOVE_Z Run G28 XY to zero out their kinematic_position, or run SET_KINEMATIC_POSITION X_nohome={}, Y_nohome={} to force zero.'.format(
                            limits[0][0] > limits[0][1], limits[1][0] > limits[1][1]))
                        return
                    rail_z = [r for r in self.toolhead.kin.rails if r.get_name() == 'stepper_z']
                    position_min, position_max = rail_z[0].get_range()
                    if limits[2][0] > limits[2][1]:
                        self.run_script_from_command('SET_KINEMATIC_POSITION Z=%f' % position_max)
                    pos = self.toolhead.get_position()
                    pos[2] = min(position_max, max(pos[2] + run_dis, position_min))
                    old_hold = [v for v in self.pres.tri_hold]
                    self.pres.tri_hold = [int(v * run_rdo) for v in self.pres.tri_hold]
                    hmove = homing.HomingMove(self.printer, [(probe.mcu_probe, 'probe')])
                    hmove.homing_move(pos, run_spd, probe_pos=True, triggered=True, check_triggered=False)
                    self.pres.tri_hold = [v for v in old_hold]
                    end_pos = self.toolhead.get_position()
                    if hasattr(self.vir_sdcd, 'run_dis'):
                        self.vir_sdcd.run_dis = end_pos[2] - start_pos[2]
                        self.print_msg('SYN_PROBE', 'start_pos:{} end_pos:{}  self.v_sd.run_dis:{}'.format(
                            start_pos, end_pos, self.vir_sdcd.run_dis), True)
            self.printer.get_reactor().register_callback(syn_probe)
        elif not run_sta:
            self.pres.cmd_stop.send([self.pres.oid, 0])
            self.printer.get_reactor().pause(self.printer.get_reactor().monotonic() + 0.2)
            self.pres.cmd_stop.send([self.pres.oid, 1])

    cmd_BED_MESH_CALIBRATE_help = 'Perform Mesh Bed Leveling by prtouch.'

    def cmd_BED_MESH_CALIBRATE(self, gcmd: GCodeCommand):
        gcode_file = gcmd.get('GCODE_FILE', default=None)
        start_time = time.time()
        reactor = self.printer.get_reactor()
        eventtime = reactor.monotonic()
        chamber_temp_list = []
        self.g29_stat = True
        self.bak_zacc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only(),
                         self.toolhead.square_corner_velocity, self.toolhead.kin.get_max_z_velocity(), self.toolhead.kin.get_max_z_accel()]
        cfg_printer = self.config.getsection('printer')
        self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            cfg_printer.getfloat('max_accel', default=self.toolhead.get_max_accel()),
            cfg_printer.getfloat('max_accel_to_decel', default=self.toolhead.get_max_accel_to_decel()),
            cfg_printer.getfloat('max_velocity', default=self.toolhead.get_max_velocity_only()),
            cfg_printer.getfloat('square_corner_velocity', default=self.toolhead.square_corner_velocity)))
        self.toolhead.kin.set_max_z_accel(self.tri_zacc)
        self.toolhead.kin.set_max_z_velocity(cfg_printer.getfloat('max_z_velocity', default=self.toolhead.kin.get_max_z_velocity()))
        probe = self.printer.lookup_object('probe', None)
        phelper = self.bed_mesh.bmc.probe_helper
        if self.bed_mesh.get_mesh() is not None:
            src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
            pos_pots = list(phelper.probe_points)
            exist_points = len(src_matx) * len(src_matx[0])
            config_points = len(pos_pots)
            self.gcode.respond_info('exist_points[%d], config_points[%d]' % (exist_points, config_points))

        def cal_bst_probe_z(add_pos=None, cal_pos=None):
            return self.def_hmvz_quick

        def probe_abnormal_retry(pos_x, pos_y):
            prozs, self.pro_idxs = [], []
            for idx_tri, tri_pos in enumerate([[-0.25, 0.25], [0.25, 0.25], [0.25, -0.25], [-0.25, -0.25], [0, 0]]):
                gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {
                    'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
                probe_z = self.probe.run_probe(gcode_cmd)[2]
                prozs.append(probe_z)
                can_brk = self.pro_idxs[-1][2] <= self.max_chps
                logging.info('probe_z is %f, can_brk is %s', probe_z, can_brk)
                up_pos = [pos_x + (0 if can_brk else tri_pos[0]),
                          pos_y + (0 if can_brk else tri_pos[1])] + [cal_bst_probe_z() if can_brk else probe_z + self.g2x_ahig]
                self.gcode_move(up_pos, self.quick_lift_speed)
                if can_brk:
                    break
            bst_z = prozs[min(range(len(self.pro_idxs)), key=lambda x: self.pro_idxs[x][2])]
            logging.info('pos_x = %f ,pos_y = %f, min_idx: %s bst_z(bst_z): %s', pos_x, pos_y,
                         min(range(len(self.pro_idxs)), key=lambda x: self.pro_idxs[x][2]), bst_z)
            return round(bst_z, 3)

        def get_regional_cal_data(gcode_file):
            vs = self.printer.lookup_object('virtual_sdcard', None)
            gcode_file = os.path.join(vs.sdcard_dirname, gcode_file)
            try:
                with open(gcode_file, 'r') as f:
                    min_range = list(self.bed_mesh.bmc.mesh_min)
                    max_range = list(self.bed_mesh.bmc.mesh_max)
                    while True:
                        line = f.readline()
                        if line == '' or line.startswith('G0') or line.startswith('G1'):
                            break
                        line = line.strip()
                        min_range[0] = float(line.removeprefix('; MINX =').strip()) if line.startswith('; MINX =') else min_range[0]
                        min_range[1] = float(line.removeprefix('; MINY =').strip()) if line.startswith('; MINY =') else min_range[1]
                        max_range[0] = float(line.removeprefix('; MAXX =').strip()) if line.startswith('; MAXX =') else max_range[0]
                        max_range[1] = float(line.removeprefix('; MAXY =').strip()) if line.startswith('; MAXY =') else max_range[1]
            except Exception as e:
                self.check_reise(True, 'BED_MESH_CALIBRATE', PR_ERR_CODE_REGION_G29, vals=[str(e)])
            check_min_range = list(self.bed_mesh.bmc.mesh_min)
            check_max_range = list(self.bed_mesh.bmc.mesh_max)
            if (min_range[0] < check_min_range[0] or max_range[0] > check_max_range[0] or min_range[0] >= max_range[0] or
                    min_range[1] < check_min_range[1] or max_range[1] > check_max_range[1] or min_range[1] >= max_range[1]):
                self.gcode.respond_info('get the model XY maximum and minimum data exception')
                min_range = check_min_range
                max_range = check_max_range
            src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
            pos_pots = list(phelper.probe_points)
            pos_matx = [pos_pots[i:i + len(src_matx[0])][::1 if math.floor(i / len(src_matx[0])) % 2 == 0 else -1]
                        for i in range(0, len(pos_pots), len(src_matx[0]))]
            x_row, y_col = [v[0] for v in pos_matx[0]], [v[0][1] for v in pos_matx]
            start_x = max(0, [i for i, v in enumerate(x_row) if v >= min_range[0]][0] - 1)
            start_y = max(0, [i for i, v in enumerate(y_col) if v >= min_range[1]][0] - 1)
            end_x = ([i for i, v in enumerate(x_row) if v >= max_range[0]] + [len(pos_matx[0]) - 1])[0]
            end_y = ([i for i, v in enumerate(y_col) if v >= max_range[1]] + [len(pos_matx[0]) - 1])[0]
            re_cnt = (end_x - start_x + 1) * (end_y - start_y + 1)
            pb_cnt = 3 if re_cnt <= len(pos_pots) // 5 else (2 if re_cnt <= len(pos_pots) * 3 // 5 else 1)
            self.print_msg('GCODE_FILE', '[MINX, MINY, MAXX, MAXY] = [%.2f, %.2f, %.2f, %.2f], [START_X, START_Y, END_X, END_Y] = [%d, %d, %d, %d], RE_CNT=%d, PB_CNT=%d' % (
                min_range[0], min_range[1], max_range[0], max_range[1], start_x, start_y, end_x, end_y, re_cnt, pb_cnt))
            return start_x, start_y, end_x, end_y, re_cnt, pos_pots, pos_matx

        self.disturb_ctl(True)
        self.isCalibrateFlg = True
        regional_prtouch_switch = self.regional_prtouch_switch
        x_cnt, y_cnt = bed_mesh.parse_config_pair(self.config.getsection('bed_mesh'), 'probe_count', 3, minval=3)
        if gcode_file is not None and self.bed_mesh.get_mesh() is not None:
            start_x, start_y, end_x, end_y, re_cnt, pos_pots, reg_pos_matx = get_regional_cal_data(gcode_file)
            if 0 <= self.reg_prtouch_percentage <= 1 and re_cnt >= len(pos_pots) * self.reg_prtouch_percentage:
                regional_prtouch_switch = False
        if gcode_file is not None and self.bed_mesh.get_mesh() is not None and exist_points == config_points and regional_prtouch_switch is True:
            old_mesh = self.bed_mesh.get_mesh()
            self.bed_mesh.set_mesh(None)
            self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], phelper.speed)
            if self.high_low_temp_leveling and self.heater_bed.target_temp < 80:
                for x in range(start_x, end_x + 1):
                    for y in (range(start_y, end_y + 1) if x % 2 == 0 else range(end_y, start_y - 1, -1)):
                        self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
                        src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
            else:
                for y in range(start_y, end_y + 1):
                    y_range = range(start_x, end_x + 1) if y % 2 == 0 else range(end_x, start_x - 1, -1)
                    for x in y_range:
                        self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
                        src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
            self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], phelper.speed)
            for y in range(len(reg_pos_matx)):
                for x in range(len(reg_pos_matx[-1]) - 1, -1, -1):
                    if (y == 0 and reg_pos_matx[y][x][0] <= 150) or (x == 0 and reg_pos_matx[y][x][1] <= 150):
                        self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
                        src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
            reg_src_matx = self.probe_outlier_check(src_matx)
            logging.info('[BED_MESH_FALL_COMP] self.heater_bed.target_temp is %s', self.heater_bed.target_temp)
            if self.heater_bed.target_temp > 80:
                logging.info('[BED_MESH_FALL_COMP] use comp mesh !!!')
                for value, func in ((self.fall_comp_diagonal_value, self.bed_mesh_fall_comp_diagonal),
                                    (self.fall_comp_axis_value, self.bed_mesh_fall_comp_axis)):
                    if value:
                        reg_src_matx = func(reg_src_matx, value)
            logging.info('Region Levelling is over !!!')
            self.bed_mesh.set_mesh(old_mesh)
            self.bed_mesh.z_mesh.build_mesh(reg_src_matx)
            self.bed_mesh.set_mesh(self.bed_mesh.z_mesh)
        else:
            profile_name = gcmd.get('PROFILE', 'default')
            self.bed_mesh.bmc._profile_name = profile_name
            if not profile_name.strip():
                raise gcmd.error("Value for parameter 'PROFILE' must be specified")
            self.bed_mesh.set_mesh(None)
            self.bed_mesh.bmc.update_config(gcmd)
            self.phelper.results = []
            manual_probe.verify_no_manual_probe(self.printer)
            if x_cnt != y_cnt or x_cnt % 2 == 0:
                raise self.printer.command_error(str('错误: 由于已修改调平路径方式由S型, 改为螺旋线型, 故[bed_mesh] probe_count: x, y中, 必须x=y, x与y必须是奇数。'))
            x = y = dx = 0
            dy = -1
            points = []
            for n in range(max(x_cnt, y_cnt) ** 2):
                if abs(x) <= x_cnt // 2 and abs(y) <= y_cnt // 2:
                    points.append((x + math.floor(x_cnt / 2), y + math.floor(y_cnt / 2)))
                if x == y or (x < 0 and x == -y) or (x > 0 and x == 1 - y):
                    dx, dy = -dy, dx
                x, y = x + dx, y + dy
            pos_pots = list(phelper.probe_points)
            pos_matx = [pos_pots[i:i + x_cnt][::1 if math.floor(i / x_cnt) % 2 == 0 else -1] for i in range(0, len(pos_pots), x_cnt)]
            src_matx = [[list(v) + [0] for v in line] for line in pos_matx]
            self.probe.multi_probe_begin()
            for idx_pt, pt in enumerate(points):
                pro_pos = src_matx[pt[0]][pt[1]]
                bst_z = cal_bst_probe_z(pro_pos[:2])
                self.gcode_move(pro_pos[:2] + [bst_z], self.rdy_sped)
                src_matx[pt[0]][pt[1]][2] = probe_abnormal_retry(pro_pos[0], pro_pos[1])
                cal_bst_probe_z(None, src_matx[pt[0]][pt[1]])
            self.g28_temp = self.heater.smoothed_temp
            if self.enable_bedmesh_offset:
                bed_mesh_center_point = src_matx[math.floor(x_cnt / 2)][math.floor(y_cnt / 2)]
                src_matx = [[v[:2] + [v[2] - bed_mesh_center_point[2]] for v in line] for line in src_matx]
                self.print_msg('G29_PROBE', msg='bed_mesh_center_point=%s' % str(bed_mesh_center_point))
            self.phelper.results = [v for idx, line in enumerate(src_matx) for v in line[::1 if idx % 2 == 0 else -1]]
            self.toolhead.get_last_move_time()
            self.phelper.finalize_callback(self.phelper.probe_offsets, self.phelper.results)
            self.probe.multi_probe_end()
            logging.info('Entire Levelling is over !!!')
            if self.enable_bedmesh_offset:
                self.prec_get_zeor_z()
        self.isCalibrateFlg = False
        self.disturb_ctl(False)
        self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
            self.bak_zacc[0], self.bak_zacc[1], self.bak_zacc[2], self.bak_zacc[3]))
        self.toolhead.kin.set_max_z_velocity(self.bak_zacc[4])
        self.toolhead.kin.set_max_z_accel(self.bak_zacc[5])
        if self.bed_mesh.get_mesh() is not None:
            self.bed_mesh.get_mesh().set_z_temp_compensation_callbak(self.get_z_now_comp)
        if self.lst_mesh is not None:
            msg_lst, msg_new, msg_err = '\nLast Probed_matrix:\n', 'Now Probed_matrix:\n', 'Now - Last : \n'
            for line_lst, line_new in zip(self.lst_mesh, self.bed_mesh.get_mesh().probed_matrix):
                for x_lst, x_new in zip(line_lst, line_new):
                    msg_lst, msg_new, msg_err = msg_lst + ('\t' + self.str_round(x_lst, 2)), msg_new + ('\t' + self.str_round(x_new, 2)), msg_err + (
                        '\t' + self.str_round(x_new - x_lst, 2))
                msg_lst, msg_new, msg_err = msg_lst + '\n', msg_new + '\n', msg_err + '\n'
            self.print_msg('BED_MESH_VALS', msg_lst + '\n' + msg_new + '\n' + msg_err + '\n')
        else:
            self.run_script_from_command('BED_MESH_OUTPUT')
        self.lst_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
        end_time = time.time()
        src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
        self.print_msg('G29_TIME', 'Execution time: %.3f seconds, Time spent at each point: %.3s' % (
            end_time - start_time, (end_time - start_time) / (len(src_matx) * len(src_matx[0]))), True)
        if self.chamber_temp is not None:
            chamber_temp_now = self.chamber_temp.get_temp(eventtime)
            chamber_temp_list.append(chamber_temp_now[0])
        self.gcode_move(self.toolhead.get_position()[:2] + [10], phelper.lift_speed)
        self.gcode_move(self.pos_home[:2], phelper.speed)
        vsd = self.printer.lookup_object('virtual_sdcard')
        vsd.bed_mesh_calibate_state = True
        if self.chamber_temp is not None:
            chamber_temp_now = self.chamber_temp.get_temp(eventtime)
            chamber_temp_list.append(chamber_temp_now[0])
            self.start_print_temp = statistics.median(chamber_temp_list)
            logging.info('chamber_temp_now is %s, self.start_print_temp is %s', chamber_temp_list, self.start_print_temp)

    cmd_BED_MESH_PROFILE_help = 'Bed Mesh Persistent Storage management by prtouch.'

    def cmd_BED_MESH_PROFILE(self, gcmd):
        self.bed_mesh.pmgr.cmd_BED_MESH_PROFILE(gcmd)
        if self.bed_mesh.get_mesh() is None:
            return
        self.bed_mesh.get_mesh().set_z_temp_compensation_callbak(self.get_z_now_comp)

    def cmd_TEST_PRTOUCH(self, gcmd):
        start_time = time.time()
        for i in range(20):
            pos = self.toolhead.get_position()
            pos[0] += 1
            self.gcode_move(pos, 100, i == 19)
        end_time = time.time()
        self.print_msg('G29_TIME', 'Execution time: %.3f seconds' % (end_time - start_time), True)

    cmd_NEXT_HOMEZ_NACCU_help = 'next Z-axis reset, using accuracy detection mode..'

    def cmd_NEXT_HOMEZ_NACCU(self, gcmd):
        self.g28_nacc = True
        self.prtouch_state['g28_nacc'] = self.g28_nacc
        self.print_msg('NEXT_HOMEZ_UNACCU', msg='OK, the next Z-axis reset, using coarse detection mode.')

    def cmd_SET_CUMULATIVE_HEATING_TIME(self, gcmd):
        if self.cumulative_heating_time is None or self.temp_non_linaer_a_list is None or \
                self.temp_non_linaer_b_list is None or self.temp_non_linaer_c_list is None:
            self.gcode.respond_info('Configuration parameters are empty')
            return
        time_len = len(self.cumulative_heating_time)
        a_list_len = len(self.temp_non_linaer_a_list)
        b_list_len = len(self.temp_non_linaer_b_list)
        c_list_len = len(self.temp_non_linaer_c_list)
        if not (time_len == a_list_len and time_len == b_list_len and time_len == c_list_len):
            self.gcode.respond_info('The number of configuration parameters is not equal')
            return
        get_time = gcmd.get_int('HEATING_TIME', default=None)
        if get_time is None:
            self.gcode.respond_info('Missing HEATING_TIME parameter')
            return
        for i, val in enumerate(self.cumulative_heating_time):
            if val == get_time:
                self.temp_non_linaer_a = self.temp_non_linaer_a_list[i]
                self.temp_non_linaer_b = self.temp_non_linaer_b_list[i]
                self.temp_non_linaer_c = self.temp_non_linaer_c_list[i]
                self.gcode.respond_info('revise temp_non_linaer; a=%s, b=%s, c=%s' % (
                    self.temp_non_linaer_a, self.temp_non_linaer_b, self.temp_non_linaer_c))
                break

    def bed_mesh_fall_comp_axis(self, matrix, comp_value):
        z_matrix = np.array(matrix, dtype=np.float64)
        logging.info('[BED_MESH_FALL_COMP] z_matrix = \n%s', z_matrix)
        logging.info('[BED_MESH_FALL_COMP] comp_value = %s', comp_value)
        rows, cols = z_matrix.shape
        if len(comp_value) < cols:
            comp_value = list(comp_value) + [0] * (cols - len(comp_value))
        else:
            comp_value = comp_value[:cols]
        comp_value = [float(v) for v in comp_value]
        for j in range(cols):
            z_matrix[:, j] += comp_value[j]
        logging.info('[BED_MESH_FALL_COMP] comp_z_matrix = \n%s', z_matrix)
        return z_matrix.tolist()

    def bed_mesh_fall_comp_diagonal(self, matrix, comp_value):
        z_matrix = np.array(matrix, dtype=np.float64)
        logging.info('[BED_MESH_FALL_COMP] z_matrix = \n%s', z_matrix)
        rotated_matrix = np.rot90(z_matrix, k=1).astype(np.float64)
        logging.info('[BED_MESH_FALL_COMP] rotated_matrix = \n%s', rotated_matrix)
        logging.info('[BED_MESH_FALL_COMP] comp_value = %s', comp_value)
        rows, cols = rotated_matrix.shape
        max_d = (rows - 1) + (cols - 1)
        needed_len = max_d + 1
        if len(comp_value) < needed_len:
            comp_value = list(comp_value) + [0] * (needed_len - len(comp_value))
        else:
            comp_value = comp_value[:needed_len]
        for i in range(rows):
            for j in range(cols):
                d = i + j
                rotated_matrix[i, j] += float(comp_value[d])
        logging.info('[BED_MESH_FALL_COMP] after comp rotated_matrix = \n%s', rotated_matrix)
        z_matrix = np.rot90(rotated_matrix, k=-1)
        logging.info('[BED_MESH_FALL_COMP] after comp rotated_matrix 90 = \n%s', z_matrix)
        return z_matrix.tolist()

    cmd_BED_MESH_CAL_LOOP_help = 'Test bed mesh calibration'

    def cmd_BED_MESH_CAL_LOOP(self, gcmd: GCodeCommand):
        run = gcmd.get_int('RUN', default=1)
        ext_temp = gcmd.get_int('EXT_TEMP', default=140)
        bed_temp = gcmd.get_int('BED_TEMP', default=50)
        motor_enable = gcmd.get_int('MOTOR_ENABLE', default=1)
        bed_mesh_loop_path = '/mnt/UDISK/creality/userdata/bed_mesh_cal_loop'
        all_mesh, now_mesh, before_mesh = [], [], []
        self.run_script_from_command('M104 S%f' % ext_temp)
        self.run_script_from_command('M140 S%f' % bed_temp)
        self.run_script_from_command('G28 Z')
        self.run_script_from_command('BED_MESH_CLEAR')
        self.run_script_from_command('M109 S%f' % ext_temp)
        self.run_script_from_command('M190 S%f' % bed_temp)
        self.run_script_from_command('NOZZLE_CLEAR')
        for i in range(run + 1):
            self.run_script_from_command('G28 Z')
            self.run_script_from_command('BED_MESH_CLEAR')
            self.run_script_from_command('NEXT_HOMEZ_NACCU')
            self.run_script_from_command('G28 Z')
            self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000')
            self.run_script_from_command('BED_MESH_CALIBRATE')
            self.run_script_from_command('G1 Z5 F600')
            if i == 0:
                before_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
                with open(bed_mesh_loop_path, 'w') as f:
                    f.write('')
            else:
                now_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
                mesh_bef, mesh_new, mesh_diff = '\nBefore Probed_matrix:\n', 'Now Probed_matrix:\n', 'Now - Before : \n'
                for line_lst, line_new in zip(before_mesh, now_mesh):
                    for x_lst, x_new in zip(line_lst, line_new):
                        mesh_bef += f'\t{x_lst:+.3f}'
                        mesh_new += f'\t{x_new:+.3f}'
                        mesh_diff += f'\t{x_new - x_lst:+.3f}'
                    mesh_bef, mesh_new, mesh_diff = mesh_bef + '\n', mesh_new + '\n', mesh_diff + '\n'
                self.print_msg('BED_MESH_VALS', mesh_bef + '\n' + mesh_new + '\n' + mesh_diff + '\n')
                with open(bed_mesh_loop_path, 'a') as f:
                    f.write('******************* No.%s *******************\n' % i)
                    f.write('%s\n%s\n%s\n' % (mesh_bef, mesh_new, mesh_diff))
                    f.write('*******************  END  *******************\n\n\n')
                    f.flush()
                all_mesh.append(np.array(now_mesh))
                datasets_array = np.stack(all_mesh)
                if len(all_mesh) > 1:
                    error_values = np.max(datasets_array, axis=0) - np.min(datasets_array, axis=0)
                    mesh_error, error_sum, count = 'Mesh_diff Max - Min: \n', 0, 0
                    for row in error_values:
                        for val in row:
                            mesh_error += f'\t{val:+.3f}'
                            error_sum += abs(val)
                            count += 1
                        mesh_error += '\n'
                    avg_error = error_sum / count if count > 0 else 0.0
                    with open(bed_mesh_loop_path, 'a') as f:
                        f.write('***************** Max - Min (Summary till %s) *****************\n\n' % i)
                        f.write('extrude_temp=%s, bed_temp=%s, motor_enable=%s\n\n' % (ext_temp, bed_temp, motor_enable))
                        f.write('%s\n' % mesh_error)
                        f.write('Average error: %.3f\n' % avg_error)
                        f.write('*******************  END  *******************\n\n\n')
                        f.flush()
            if motor_enable == 0:
                self.run_script_from_command('M84')
        self.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
        self.run_script_from_command('TURN_OFF_HEATERS')
