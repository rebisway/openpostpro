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

# Example script with its own window (tkinter): holes equally spaced on a circle centered on the position of the mouse.
#
# Most scripts do not need a window: their properties are shown by the application (see rectangle.py). A script makes its own one
# when it needs more, here a choice with check boxes and a text which follows what is typed:
#   - use_properties() returns False: the application shows no dialog box and calls run() at once;
#   - run() builds the window and waits until it is closed;
#   - the values are read, then compute() draws. The drawing is apart from the window, so it can be tested without it.

import math

class Cadscript:
	def __init__(self):
		self.count = 6				# number of holes
		self.circle = 100.0			# diameter of the circle which holds the centers
		self.hole = 8.0				# diameter of a hole
		self.angle = 0.0			# angle of the first hole, in degrees
		self.draw_circle = False	# also draw the circle of the centers
		self.center_point = True	# a point at the center

		self.en_us = {'description': 'Bolt circle (own window)', 'count': 'Number of holes', 'circle': 'Diameter of the circle',
			'hole': 'Diameter of the holes', 'angle': 'Angle of the first hole', 'draw_circle': 'Draw the circle',
			'center_point': 'Point at the center', 'spacing': 'Between two holes: {0:.3f}', 'ok': 'Ok', 'cancel': 'Cancel',
			'invalid': 'At least one hole, positive diameters, and holes which do not touch each other.'}
		self.fr_fr = {'description': 'Perçages en cercle (fenêtre propre)', 'count': 'Nombre de trous', 'circle': 'Diamètre du cercle',
			'hole': 'Diamètre des trous', 'angle': 'Angle du premier trou', 'draw_circle': 'Dessiner le cercle',
			'center_point': 'Point au centre', 'spacing': 'Entre deux trous : {0:.3f}', 'ok': 'Ok', 'cancel': 'Annuler',
			'invalid': 'Au moins un trou, des diamètres positifs, et des trous qui ne se touchent pas.'}
		self.es_es = {'description': 'Taladros en círculo (ventana propia)', 'count': 'Número de agujeros', 'circle': 'Diámetro del círculo',
			'hole': 'Diámetro de los agujeros', 'angle': 'Ángulo del primer agujero', 'draw_circle': 'Dibujar el círculo',
			'center_point': 'Punto en el centro', 'spacing': 'Entre dos agujeros: {0:.3f}', 'ok': 'Aceptar', 'cancel': 'Cancelar',
			'invalid': 'Al menos un agujero, diámetros positivos y agujeros que no se toquen.'}

		self.Language = {'en-us': self.en_us, 'fr-fr': self.fr_fr, 'es-es': self.es_es}
		self.lang = self.en_us

	def set_language(self, value):
		self.lang = self.Language.get(value, self.en_us)	# unknown language: English

	def get_description(self):
		return self.lang['description']

	def get_category(self):
		return 'examples'

	# set the reference to the cad core object, do not modify
	def set_core(self, value):
		self.core = value

	# the script has its own window: no dialog box of the application
	def use_properties(self):
		return False

	def get_properties_count(self):
		return 0

	# distance between the edges of two neighbour holes (the diameter of the circle minus the hole for a single one)
	def spacing(self, count, circle, hole):
		if count < 2:
			return circle - hole
		return circle * math.sin(math.pi / count) - hole

	def valid(self, count, circle, hole):
		return count >= 1 and count <= 1000 and circle > 0 and hole > 0 and (count < 2 or self.spacing(count, circle, hole) > 0)

	# draws the holes, false if the values are not usable
	def compute(self):
		if not self.valid(self.count, self.circle, self.hole):
			return False
		x = self.core.mouse_x
		y = self.core.mouse_y
		for i in range(self.count):
			a = math.radians(self.angle + 360.0 * i / self.count)
			self.core.circle(x + self.circle / 2 * math.cos(a), y + self.circle / 2 * math.sin(a), self.hole / 2)
		if self.draw_circle:
			self.core.circle(x, y, self.circle / 2)
		if self.center_point:
			self.core.point(x, y)
		return True

	def run(self):
		# imported here: the script is loaded even where tkinter is not installed
		import tkinter as tk

		window = tk.Tk()
		window.title(self.get_description())
		window.resizable(False, False)
		window.attributes('-topmost', True)		# above the window of the application

		frame = tk.Frame(window, padx=10, pady=10)
		frame.pack()

		# one line for each number: its name and its field
		fields = {}
		for row, key in enumerate(('count', 'circle', 'hole', 'angle')):
			tk.Label(frame, text=self.lang[key], anchor='w').grid(row=row, column=0, sticky='w', padx=(0, 8), pady=2)
			fields[key] = tk.StringVar(window, value=str(getattr(self, key)))
			entry = tk.Entry(frame, textvariable=fields[key], width=12)
			entry.grid(row=row, column=1, pady=2)
			if row == 0:
				entry.focus_set()
				entry.select_range(0, 'end')

		# the check boxes
		boxes = {}
		for row, key in enumerate(('draw_circle', 'center_point'), start=4):
			boxes[key] = tk.BooleanVar(window, value=getattr(self, key))
			tk.Checkbutton(frame, text=self.lang[key], variable=boxes[key]).grid(row=row, column=0, columnspan=2, sticky='w')

		# a text which follows what is typed
		message = tk.Label(frame, anchor='w', justify='left', wraplength=300)
		message.grid(row=6, column=0, columnspan=2, sticky='w', pady=6)

		# the numbers of the fields, None while one of them is not a number
		def read():
			try:
				return (int(fields['count'].get()), float(fields['circle'].get().replace(',', '.')),
					float(fields['hole'].get().replace(',', '.')), float(fields['angle'].get().replace(',', '.')))
			except ValueError:
				return None

		def update(*unused):
			values = read()
			if values is not None and self.valid(*values[:3]):
				message.config(text=self.lang['spacing'].format(self.spacing(*values[:3])), fg='black')
				ok.config(state='normal')
			else:
				message.config(text=self.lang['invalid'], fg='red')
				ok.config(state='disabled')

		accepted = [False]

		def accept(*unused):
			values = read()
			if values is None or not self.valid(*values[:3]):
				return
			self.count, self.circle, self.hole, self.angle = values
			self.draw_circle = boxes['draw_circle'].get()
			self.center_point = boxes['center_point'].get()
			accepted[0] = True
			window.quit()

		buttons = tk.Frame(frame)
		buttons.grid(row=7, column=0, columnspan=2)
		ok = tk.Button(buttons, text=self.lang['ok'], width=10, command=accept)
		ok.pack(side='left', padx=4)
		tk.Button(buttons, text=self.lang['cancel'], width=10, command=window.quit).pack(side='left', padx=4)

		window.bind('<Return>', accept)
		window.bind('<Escape>', lambda event: window.quit())
		window.protocol('WM_DELETE_WINDOW', window.quit)
		for variable in fields.values():
			variable.trace_add('write', update)
		update()

		# in the middle of the screen
		window.update_idletasks()
		window.geometry('+%d+%d' % ((window.winfo_screenwidth() - window.winfo_width()) // 2,
			(window.winfo_screenheight() - window.winfo_height()) // 2))

		window.mainloop()		# waits until quit() is called
		window.destroy()

		if accepted[0]:
			self.compute()
