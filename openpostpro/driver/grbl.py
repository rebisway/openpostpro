# OpenPostPro - www.rebisway.com - contact@rebisway.com
# Copyright (C) 2024-2026 Thomas Gourgnier
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU Affero General Public License as
# published by the Free Software Foundation, either version 3 of the
# License, or (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU Affero General Public License for more details.
#
# You should have received a copy of the GNU Affero General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

# Machine driver for GRBL 1.1: sends a G-code program through a serial line.
#
# The driver never touches the port. The application opens it with the settings given by start(), then in a loop:
#   - poll(now) returns the bytes to write (now: a time in seconds),
#   - receive(bytes) takes what the machine answered and returns the events.
#
# Events (tuples):
#   ('ready', version)               the machine answered, the program can be started
#   ('done', line)                   the line of the file (from 1) has been accepted by the machine
#   ('position', state, x, y, z)     state is Idle, Run, Hold, Alarm...
#   ('executing', line)              the lines before this one are machined (when GRBL reports its buffers, Bf)
#   ('tool', line, number)           tool change: change the tool, then call resume()
#   ('error', line, code)            the machine refused a line: nothing more is sent, the machine is held
#   ('alarm', code)                  the machine stopped on an alarm
#   ('message', text)                any other answer
#   ('finished',)                    all the lines are done and the machine is idle
#
# The lines are streamed by counting the characters, so the receive buffer of GRBL stays filled without overflowing:
# the moves follow each other without a stop.

import re

BUFFER = 127		# characters GRBL can keep waiting
STATUS_PERIOD = 0.2	# seconds between two position requests
PLANNER = 15		# moves GRBL plans ahead


def clean(line):
	"""The line as it is sent: without comments, spaces nor program markers."""
	line = re.sub(r'\([^)]*\)', '', line)
	line = line.split(';')[0]
	line = ''.join(line.split()).upper()
	return '' if line == '%' else line


class Driver:
	def __init__(self):
		self.reset_program()
		self.ready = False
		self.state = ''			# unknown after an answer, until the next status report
		self.offset = [0.0, 0.0, 0.0]	# of the work coordinates, when GRBL reports machine ones

	def get_description(self):
		return 'GRBL 1.1'

	def reset_program(self):
		self.queue = []			# (file line, text) still to be sent
		self.sent = []			# (file line, size, moves) sent and not answered yet
		self.moves = []			# lines of the moves accepted by the machine
		self.accepted = 0		# the last line accepted
		self.running = False
		self.paused = False
		self.failed = False
		self.tool = 0
		self.tool_line = 0		# line of the tool change the driver waits at, 0 for none
		self.ending = False		# all lines answered, waiting for the end of the moves
		self.skipped = []		# empty lines, done without being sent
		self.pending_tool = None	# tool change event not yet given

	def start(self, options=None):
		"""Settings of the port, and the bytes which restart the machine."""
		self.reset_program()
		self.ready = False
		self.input = b''
		self.next_status = 0.0
		return {'baud': 115200, 'bits': 8, 'parity': 'N', 'stop': 1, 'flow': 'none', 'init': b'\x18'}

	def load(self, lines):
		"""The program, one string for each line of the file."""
		self.reset_program()
		for number, line in enumerate(lines, 1):
			self.queue.append((number, clean(line)))

	def run(self):
		if self.ready and self.queue:
			self.running = True

	def pause(self):
		if not self.running:
			return b''
		self.paused = True
		return b'!'

	def resume(self):
		if not self.running or self.failed:
			return b''
		self.paused = False
		if self.tool_line:
			# the tool is changed: the line of the change is done
			self.skipped.append(self.tool_line)
			self.tool_line = 0
			return b''
		return b'~'

	def stop(self):
		"""Stops the machine at once and forgets the program."""
		self.reset_program()
		self.ready = False
		return b'!\x18'

	def poll(self, now):
		out = b''
		if self.ready and now >= self.next_status:
			self.next_status = now + STATUS_PERIOD
			out += b'?'
		while self.running and not self.paused and self.queue:
			number, text = self.queue[0]
			if not text:
				self.queue.pop(0)
				self.skipped.append(number)
				continue
			tool = re.search(r'T(\d+)', text)
			if re.search(r'M0*6(?!\d)', text):
				# GRBL has no tool change: wait until the moves are done and ask for it
				if self.sent or self.state != 'Idle':
					break
				if tool:
					self.tool = int(tool.group(1))
				self.queue.pop(0)
				self.paused = True
				self.tool_line = number
				self.pending_tool = (number, self.tool)
				break
			data = (text + '\n').encode('ascii', 'replace')
			waiting = sum(item[1] for item in self.sent)
			# a setting ($) is written in the memory of the board: it travels alone
			alone = text.startswith('$') or any(item[3] for item in self.sent)
			if self.sent and (alone or waiting + len(data) > BUFFER):
				break
			if tool:
				self.tool = int(tool.group(1))
			self.queue.pop(0)
			moves = re.search(r'[XYZ]', text) is not None and not text.startswith('$')
			self.sent.append((number, len(data), moves, text.startswith('$')))
			out += data
			if text.startswith('$'):
				break
		return out

	def receive(self, data):
		events = []
		self.input += data
		while b'\n' in self.input:
			raw, self.input = self.input.split(b'\n', 1)
			text = raw.decode('ascii', 'replace').strip()
			if text:
				self.answer(text, events)
		self.progress(events)
		return events

	def progress(self, events):
		if self.pending_tool:
			events.append(('tool',) + self.pending_tool)
			self.pending_tool = None
		while self.skipped:
			events.append(('done', self.skipped.pop(0)))
		if self.running and not self.queue and not self.sent and not self.tool_line:
			if self.ending and self.state == 'Idle':
				self.running = False
				self.ending = False
				events.append(('finished',))
			elif not self.ending:
				# a new position is needed: the last one may be older than the last move
				self.ending = True
				self.state = ''
				self.next_status = 0.0

	def answer(self, text, events):
		if text == 'ok' or text.startswith('error:'):
			if not self.sent:
				events.append(('message', text))
				return
			number, _, moves, _ = self.sent.pop(0)
			self.state = ''		# the reports received before are older than this line
			if text == 'ok':
				self.accepted = number
				if moves:
					self.moves.append(number)
				events.append(('done', number))
			elif not self.failed:
				self.failed = True
				self.paused = True
				self.queue = []
				code = text[6:]
				events.append(('error', number, int(code) if code.isdigit() else 0))
		elif text.startswith('<') and text.endswith('>'):
			self.status(text[1:-1], events)
		elif text.startswith('Grbl'):
			# a restart during a program: it is lost
			if self.running:
				self.reset_program()
				events.append(('alarm', 0))
			self.ready = True
			self.next_status = 0.0
			events.append(('ready', text.split(' ')[1] if ' ' in text else ''))
		elif text.startswith('ALARM:'):
			self.reset_program()
			code = text[6:]
			events.append(('alarm', int(code) if code.isdigit() else 0))
		else:
			events.append(('message', text))

	def status(self, text, events):
		fields = text.split('|')
		self.state = fields[0].split(':')[0]
		values = dict(field.split(':', 1) for field in fields[1:] if ':' in field)
		try:
			if 'WCO' in values:
				self.offset = [float(v) for v in values['WCO'].split(',')][:3]
			if 'WPos' in values:
				position = [float(v) for v in values['WPos'].split(',')][:3]
			elif 'MPos' in values:
				machine = [float(v) for v in values['MPos'].split(',')][:3]
				position = [m - o for m, o in zip(machine, self.offset)]
			else:
				return
		except ValueError:
			return
		events.append(('position', self.state) + tuple(position))
		if 'Bf' in values and self.accepted:
			free = values['Bf'].split(',')[0]
			if free.isdigit():
				planned = max(0, PLANNER - int(free))
				if 0 < planned <= len(self.moves):
					events.append(('executing', self.moves[-planned]))
				elif planned == 0:
					events.append(('executing', self.accepted + 1))
