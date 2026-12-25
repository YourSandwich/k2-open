# Parse gcode commands
#
# Copyright (C) 2016-2021  Kevin O'Connor <kevin@koconnor.net>
#
# Cut on 2026-12-22 from klippy/gcode.py of https://github.com/CrealityOfficial/K2_Series_Klipper at
# 2a6fb6d0d4c7985203d96a34beda3361c81df6b8: only what the modules and scenarios call, unchanged but
# for what is marked as ours and the three 'return self.warning', as firmware 1.1.8.0 has them.
#
# This file may be distributed under the terms of the GNU GPLv3 license.


class CommandError(Exception):
    pass

class GCodeCommand:
    error = CommandError
    def warning(self, message):  # ours: firmware 1.1.8.0 prints it and goes on, where the published file raises
        return None
    def __init__(self, gcode, command, commandline, params, need_ack):
        self._command = command
        self._commandline = commandline
        self._params = params
        self._need_ack = need_ack
        # Method wrappers
        self.respond_info = gcode.respond_info
        self.respond_raw = gcode.respond_raw
    def get_command(self):
        return self._command
    def get_commandline(self):
        return self._commandline
    def get_command_parameters(self):
        return self._params
    def get_raw_command_parameters(self):
        command = self._command
        if command.startswith("M117 ") or command.startswith("M118 "):
            command = command[:4]
        rawparams = self._commandline
        urawparams = rawparams.upper()
        if not urawparams.startswith(command):
            rawparams = rawparams[urawparams.find(command):]
            end = rawparams.rfind('*')
            if end >= 0:
                rawparams = rawparams[:end]
        rawparams = rawparams[len(command):]
        if rawparams.startswith(' '):
            rawparams = rawparams[1:]
        return rawparams
    def ack(self, msg=None):
        if not self._need_ack:
            return False
        ok_msg = "ok"
        if msg:
            ok_msg = "ok %s" % (msg,)
        self.respond_raw(ok_msg)
        self._need_ack = False
        return True
    # Parameter parsing helpers
    class sentinel: pass
    def get(self, name, default=sentinel, parser=str, minval=None, maxval=None,
            above=None, below=None):
        value = self._params.get(name)
        if value is None:
            if default is self.sentinel:
                raise self.error("""{"code":"key251", "msg":"Error on '%s': missing %s", "values":["%s",%s"]}"""
                                 % (self._commandline, name, self._commandline, name))
            return default
        try:
            value = parser(value)
        except:
            return self.warning(
                             """{"code":"key171", "msg": "Unable to parse '%s' as a  %s", "values": ["%s", "%s"]}""" % (self._commandline, value,
                                                                                                                  self._commandline, value)
                             )
        if minval is not None and value < minval:
            return self.warning("""{"code":"key252","msg":"Error on '%s': %s must have minimum of %s","values":["%s","%s","%s"]}"""
                             % (self._commandline, name, minval, self._commandline, name, minval))
        if maxval is not None and value > maxval:
            return self.warning("""{"code":"key253", "msg":"Error on '%s': %s must have maximumof %s", "values":["%s","%s","%s"]}"""
                             % (self._commandline, name, maxval, self._commandline, name, maxval))
        if above is not None and value <= above:
            raise self.error("""{"code":"key254", "msg":"Error on '%s': %s must be above %s", "values":["%s","%s","%s"]}"""
                             % (self._commandline, name, above, self._commandline, name, above))
        if below is not None and value >= below:
            raise self.error("""{"code":"key255", "msg":"Error on '%s': %s must be below %s", "values":["%s","%s","%s"]}"""
                             % (self._commandline, name, below, self._commandline, name, below))
        return value
    def get_int(self, name, default=sentinel, minval=None, maxval=None):
        return self.get(name, default, parser=int, minval=minval, maxval=maxval)
    def get_float(self, name, default=sentinel, minval=None, maxval=None,
                  above=None, below=None):
        return self.get(name, default, parser=float, minval=minval,
                        maxval=maxval, above=above, below=below)


# Ours, standing in for the class firmware 1.1.8.0 added: what box_wrapper's BoxError takes from it.
class ModuleCommandError(CommandError):
    def __init__(self, message):
        super().__init__(message)
        self.message = message
