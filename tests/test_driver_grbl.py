# GRBL driver tested against the virtual machine (openpostpro/driver): no board nor serial port needed.
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'openpostpro', 'driver'))

import grbl
import grbl_emulator

checks = failures = 0


def check(condition, message):
	global checks, failures
	checks += 1
	if not condition:
		failures += 1
		print('  FAIL', message)


class Link:
	"""The loop of the application: the bytes of one side go to the other one while the time passes."""
	def __init__(self):
		self.driver = grbl.Driver()
		self.machine = grbl_emulator.Machine()
		self.now = 0.0
		self.events = []
		self.machine.write(self.driver.start()['init'])
		self.run(0.5)

	def run(self, seconds=600, until=None, step=0.01, chunk=64):
		end = self.now + seconds
		while self.now < end:
			self.machine.write(self.driver.poll(self.now))
			data = self.machine.read()
			# the answers arrive in pieces
			for i in range(0, len(data), chunk):
				self.events += self.driver.receive(data[i:i + chunk])
			self.events += self.driver.receive(b'')
			self.machine.advance(step)
			self.now += step
			if until and any(e[0] == until for e in self.events):
				return True
		return False

	def of(self, kind):
		return [e for e in self.events if e[0] == kind]


# a program with comments, empty lines and many short moves
program = ['%', '(OpenPostPro)', 'G21 G90 ; millimetres', '', 'M3 S1000', 'G0 X0 Y0 Z5', 'G1 Z-1 F300']
program += ['G1 X%.3f Y%.3f F3000' % (i * 0.5, (i % 2) * 0.5) for i in range(200)]
program += ['G2 X99.5 Y0.5 I0 J-5', 'G0 Z5', 'G0 X0 Y0', 'M5', 'M30']

print('connection')
link = Link()
check(link.of('ready') and link.of('ready')[0][1] == '1.1h', 'the version is read')

print('a whole program')
link.driver.load(program)
link.driver.run()
check(link.run(until='finished'), 'finished')
check([e[1] for e in link.of('done')] and sorted(e[1] for e in link.of('done')) == list(range(1, len(program) + 1)),
	'each line is done once')
check(not link.machine.overflow, 'the buffer of the machine never overflows')
check(link.machine.received == [grbl.clean(l) for l in program if grbl.clean(l)], 'the lines arrive in order')
check(not link.of('error') and link.machine.state() == 'Idle', 'no error, idle')
last = link.of('position')[-1]
check(last[1] == 'Idle' and abs(last[2]) < 0.001 and abs(last[3]) < 0.001 and abs(last[4] - 5) < 0.001, 'last position')

lines = [e[1] for e in link.of('executing')]
check(lines == sorted(lines) and lines[-1] == len(program) + 1, 'the line machined only goes forward, to the end')

print('the line which is machined')
link = Link()
link.driver.load(['G1 X10 F600', 'G1 X20', 'G1 X30'])
link.driver.run()
link.run(1.5)
check(link.of('executing')[-1][1] == 2 or link.of('executing')[-1][1] == 1, 'not the last line accepted')
check(len(link.of('done')) == 3, 'although all are accepted')

print('pause and resume')
link = Link()
link.driver.load(['G1 X100 F600'])
link.driver.run()
link.run(2)
link.machine.write(link.driver.pause())
held = list(link.machine.position)
link.run(3)
check(link.machine.position == held and 0 < held[0] < 100, 'held on the way')
check(not link.of('finished'), 'not finished while held')
link.machine.write(link.driver.resume())
check(link.run(until='finished') and abs(link.machine.position[0] - 100) < 0.001, 'resumed to the end')

print('stop')
link = Link()
link.driver.load(program)
link.driver.run()
link.run(1)
link.machine.write(link.driver.stop())
count = len(link.machine.received)
link.run(2)
check(link.machine.state() == 'Idle' and len(link.machine.received) == count, 'nothing more after a stop')
check(link.driver.ready, 'ready again after the restart')

print('a refused line')
link = Link()
link.driver.load(['G21', 'G90.1', 'G1 X1 F100'] + ['G1 X%d' % i for i in range(60)])
link.driver.run()
link.run(10)
check(link.of('error') == [('error', 2, 20)], 'the line and the code: %s' % link.of('error'))
check(len(link.machine.received) < 40 and not link.of('finished'), 'the sending stops')
check(link.driver.resume() == b'', 'no resume after an error')

print('tool change')
link = Link()
link.driver.load(['G1 X10 F600', 'T2 M6', 'G1 X20'])
link.driver.run()
check(link.run(until='tool'), 'asked')
check(link.of('tool') == [('tool', 2, 2)], 'line and number')
check(link.machine.state() == 'Idle' and abs(link.machine.position[0] - 10) < 0.001, 'after the end of the moves')
link.run(2)
check(abs(link.machine.position[0] - 10) < 0.001, 'waits for the user')
link.machine.write(link.driver.resume())
check(link.run(until='finished') and abs(link.machine.position[0] - 20) < 0.001, 'goes on')
check(sorted(e[1] for e in link.of('done')) == [1, 2, 3], 'the change is counted')

print('alarm')
link = Link()
link.driver.load(['G1 X100 F600'])
link.driver.run()
link.run(1)
link.machine.trip(1)
link.run(1)
check(link.of('alarm') == [('alarm', 1)] and not link.driver.running, 'the program is dropped')

print('answers cut anywhere')
link = Link()
link.driver.load(program[:30])
link.driver.run()
check(link.run(until='finished', chunk=1) and not link.of('error'), 'one byte at a time')

print('a file of the post-processor')
link = Link()
link.driver.load(['N10 (TOOLPATH [a])', 'N20 G0 X1.000 Y2.000', 'N30 G1 Z-1.000 F200'])
link.driver.run()
check(link.run(until='finished') and not link.of('error'), 'numbered lines')

print('file sending')
import plain
driver = plain.Driver()
driver.start({'baud': 9600})
events = driver.receive(b'')
check(events == [('ready', '')], 'ready at once')
lines = ['N%d G1 X%d' % (i, i) for i in range(300)]
driver.load(lines)
driver.run()
first = driver.poll(0.0)
check(len(first) == plain.AHEAD, 'a first block in advance')
check(driver.poll(0.0) == b'', 'then at the speed of the port')
sent = first + driver.poll(0.1)
check(len(sent) == plain.AHEAD + 96, 'a tenth of a second at 9600 baud')
driver.pause()
check(driver.poll(0.2) == b'', 'paused')
driver.resume()
now = 0.2
events = []
while driver.running and now < 60:
	now += 0.02
	sent += driver.poll(now)
	events += driver.receive(b'')
check(sent == b''.join(l.encode() + b'\r\n' for l in lines), 'the whole file, unchanged')
check(events[-1] == ('finished',) and [e[1] for e in events if e[0] == 'done'][-1] == 300, 'finished')

print('%d checks, %d failed' % (checks, failures))
sys.exit(1 if failures else 0)
