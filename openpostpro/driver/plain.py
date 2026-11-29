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

# Machine driver which only sends the file, for the controllers which answer nothing (RS232 controllers fed "drip",
# plotters): the machine holds the sending back with the flow control of the port (XON/XOFF or the wires). Same
# interface as grbl.py.
#
# The lines are given a little ahead of the speed of the port, so the machine never waits for the next one, but not
# the whole file at once: pause and stop act quickly and the progress means something.

AHEAD = 512		# characters given in advance to the port


class Driver:
	def __init__(self):
		self.baud = 9600
		self.ready = False
		self.reset_program()

	def get_description(self):
		return 'File sending'

	def reset_program(self):
		self.data = b''
		self.ends = []			# (position of the end of a line in data, line number)
		self.position = 0
		self.running = False
		self.paused = False
		self.failed = False
		self.budget = float(AHEAD)
		self.last = None
		self.events = []

	def start(self, options=None):
		self.reset_program()
		self.ready = False
		if options:
			self.baud = options.get('baud', self.baud)
		return {'init': b''}

	def load(self, lines):
		self.reset_program()
		parts = []
		size = 0
		for number, line in enumerate(lines, 1):
			part = line.rstrip('\r\n').encode('ascii', 'replace') + b'\r\n'
			parts.append(part)
			size += len(part)
			self.ends.append((size, number))
		self.data = b''.join(parts)

	def run(self):
		if self.ready and self.data:
			self.running = True

	def pause(self):
		if self.running:
			self.paused = True
		return b''

	def resume(self):
		self.paused = False
		return b''

	def stop(self):
		self.reset_program()
		self.ready = False
		return b''

	def poll(self, now):
		elapsed = 0.0 if self.last is None else max(0.0, now - self.last)
		self.last = now
		# a character is about 10 bits on the line
		self.budget = min(float(AHEAD), self.budget + elapsed * self.baud / 10.0)
		if not self.running or self.paused:
			return b''
		size = min(int(self.budget), len(self.data) - self.position)
		out = self.data[self.position:self.position + size]
		self.position += size
		self.budget -= size
		done = 0
		while self.ends and self.ends[0][0] <= self.position:
			done = self.ends.pop(0)[1]
			self.events.append(('done', done))
		if done:
			self.events.append(('executing', done + 1))
		return out

	def receive(self, data):
		events = []
		if not self.ready:
			# nothing to wait for: the machine says nothing
			self.ready = True
			events.append(('ready', ''))
		events += self.events
		self.events = []
		if self.running and self.position >= len(self.data):
			self.running = False
			events.append(('finished',))
		return events
