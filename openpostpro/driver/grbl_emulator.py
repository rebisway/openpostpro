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

# A virtual GRBL 1.1 machine, to try the driver without a board: bytes go in with write(), time passes with
# advance(), the answers come out of read(). It keeps what matters to a sender: the receive buffer of 128
# characters, the queue of planned moves (an 'ok' waits for a free place), the duration of the moves, the status
# reports, hold, resume, reset and the usual errors. It is not a copy of the firmware: no acceleration, no limits.

import math
import re

RX_SIZE = 128
PLANNER = 15
RAPID = 3000.0		# mm per minute

SUPPORTED_G = {0, 1, 2, 3, 4, 10, 17, 18, 19, 20, 21, 28, 30, 38.2, 40, 49, 53, 54, 55, 56, 57, 58, 59, 61, 80, 90,
	91, 91.1, 92, 93, 94}
SUPPORTED_M = {0, 1, 2, 3, 4, 5, 7, 8, 9, 30}


class Machine:
	def __init__(self):
		self.overflow = False	# the sender wrote more than the buffer holds
		self.received = []		# the lines taken, in order
		self.reset()
		self.output = b''

	def reset(self):
		self.rx = b''
		self.moves = []			# [target, seconds left, seconds]
		self.position = [0.0, 0.0, 0.0]
		self.planned = [0.0, 0.0, 0.0]
		self.motion = 0
		self.feed = 0.0
		self.absolute = True
		self.unit = 1.0
		self.hold = False
		self.alarm = False

	def say(self, text):
		self.output += (text + '\r\n').encode('ascii')

	def write(self, data):
		for byte in data:
			char = bytes([byte])
			if char == b'\x18':
				self.reset()
				self.say('')
				self.say("Grbl 1.1h ['$' for help]")
			elif char == b'?':
				self.report()
			elif char == b'!':
				self.hold = bool(self.moves)
			elif char == b'~':
				self.hold = False
			else:
				if len(self.rx) >= RX_SIZE:
					self.overflow = True
				else:
					self.rx += char
		self.consume()

	def read(self):
		data, self.output = self.output, b''
		return data

	def state(self):
		if self.alarm:
			return 'Alarm'
		if self.hold:
			return 'Hold:0'
		return 'Run' if self.moves else 'Idle'

	def report(self):
		free = (PLANNER - len(self.moves), RX_SIZE - len(self.rx))
		self.say('<%s|MPos:%.3f,%.3f,%.3f|Bf:%d,%d|FS:%d,0>' % ((self.state(),) + tuple(self.position) + free + (self.feed,)))

	def trip(self, code=1):
		"""An alarm, as a limit switch would raise it."""
		self.moves = []
		self.rx = b''
		self.alarm = True
		self.say('ALARM:%d' % code)

	def advance(self, seconds):
		while seconds > 0 and self.moves and not self.hold:
			move = self.moves[0]
			step = min(seconds, move[1])
			ratio = step / move[1] if move[1] > 0 else 1.0
			self.position = [p + (t - p) * ratio for p, t in zip(self.position, move[0])]
			move[1] -= step
			seconds -= step
			if move[1] <= 1e-9:
				self.position = list(move[0])
				self.moves.pop(0)
				self.consume()
		self.consume()

	def consume(self):
		while b'\n' in self.rx and len(self.moves) < PLANNER:
			raw, rest = self.rx.split(b'\n', 1)
			line = raw.decode('ascii', 'replace').strip().upper()
			if line.startswith('$') and self.moves:
				break		# a setting waits for the end of the moves
			self.rx = rest
			self.received.append(line)
			error = self.execute(line)
			self.say('ok' if error == 0 else 'error:%d' % error)

	def execute(self, line):
		if not line:
			return 0
		if line == '$X':
			self.alarm = False
			return 0
		if self.alarm:
			return 9
		if line.startswith('$'):
			return 0
		if len(line) > 80:
			return 11
		words = re.findall(r'([A-Z])([-+]?(?:\d+\.?\d*|\.\d+))', line)
		if ''.join(letter + value for letter, value in words) != line:
			return 2
		values = {}
		moving = False
		for letter, text in words:
			value = float(text)
			if letter == 'G':
				if value not in SUPPORTED_G:
					return 20
				if value in (0, 1, 2, 3):
					self.motion = int(value)
				elif value == 90:
					self.absolute = True
				elif value == 91:
					self.absolute = False
				elif value == 20:
					self.unit = 25.4
				elif value == 21:
					self.unit = 1.0
				elif value in (4, 10, 28, 30, 92):
					return 0		# nothing moves here
			elif letter == 'M':
				if value not in SUPPORTED_M:
					return 20
			else:
				values[letter] = value
				moving = moving or letter in 'XYZ'
		if 'F' in values:
			self.feed = values['F'] * self.unit
		if not moving:
			return 0
		target = list(self.planned)
		for i, axis in enumerate('XYZ'):
			if axis in values:
				value = values[axis] * self.unit
				target[i] = value if self.absolute else target[i] + value
		length = math.dist(self.planned, target)
		if self.motion in (2, 3):
			if 'I' in values or 'J' in values:
				cx = self.planned[0] + values.get('I', 0) * self.unit
				cy = self.planned[1] + values.get('J', 0) * self.unit
				a = math.atan2(self.planned[1] - cy, self.planned[0] - cx)
				b = math.atan2(target[1] - cy, target[0] - cx)
				sweep = (a - b if self.motion == 2 else b - a) % (2 * math.pi)
				radius = math.hypot(self.planned[0] - cx, self.planned[1] - cy)
				if abs(radius - math.hypot(target[0] - cx, target[1] - cy)) > 0.5:
					return 33
				length = math.hypot(radius * (sweep or 2 * math.pi), target[2] - self.planned[2])
			elif 'R' not in values:
				return 35
		speed = RAPID if self.motion == 0 else self.feed
		if speed <= 0:
			return 22
		duration = length / speed * 60
		self.planned = target
		if duration > 0:
			self.moves.append([target, duration, duration])
		return 0
