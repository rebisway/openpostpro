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

# Example script: a rectangle drawn with four lines, its lower left corner at the position of the mouse. With a corner radius,
# the corners are quarters of circle.
# It shows the minimal structure of a script: texts by language, three properties and run().

class Cadscript:
	KEYS = ['width', 'height', 'radius']

	def __init__(self):
		self.width = 100.0
		self.height = 50.0
		self.radius = 0.0

		self.en_us = {'description': 'Rectangle', 'width': 'Width', 'height': 'Height', 'radius': 'Corner radius',
			'invalid': 'The corner radius must be between 0 and half of the smallest side.'}
		self.fr_fr = {'description': 'Rectangle', 'width': 'Largeur', 'height': 'Hauteur', 'radius': 'Rayon des coins',
			'invalid': 'Le rayon des coins doit être compris entre 0 et la moitié du plus petit côté.'}
		self.es_es = {'description': 'Rectángulo', 'width': 'Ancho', 'height': 'Alto', 'radius': 'Radio de las esquinas',
			'invalid': 'El radio de las esquinas debe estar entre 0 y la mitad del lado más corto.'}

		self.Language = {'en-us': self.en_us, 'fr-fr': self.fr_fr, 'es-es': self.es_es}

	def set_language(self, value):
		self.lang = self.Language.get(value, self.en_us)	# unknown language: English

	def get_description(self):
		return self.lang['description']

	# menu of the Scripts menu
	def get_category(self):
		return 'generation'

	# set the reference to the cad core object, do not modify
	def set_core(self, value):
		self.core = value

	def get_properties_count(self):
		return len(self.KEYS)

	# name used to save the value, it does not change with the language or the order
	def get_property_key(self, index):
		return self.KEYS[index]

	def get_property_description(self, index):
		return self.lang[self.KEYS[index]]

	def get_property(self, index):
		return getattr(self, self.KEYS[index])

	def set_property(self, index, val):
		setattr(self, self.KEYS[index], float(val))

	def run(self):
		x = self.core.mouse_x
		y = self.core.mouse_y
		w = self.width
		h = self.height
		r = self.radius
		if r < 0 or r > min(abs(w), abs(h)) / 2:
			self.core.message(self.lang['invalid'], self.lang['description'])
			return
		if r == 0:
			self.core.line(x, y, x + w, y)
			self.core.line(x + w, y, x + w, y + h)
			self.core.line(x + w, y + h, x, y + h)
			self.core.line(x, y + h, x, y)
			return

		# the lower left corner and positive sizes: the corners turn counter clockwise
		x, w = min(x, x + w), abs(w)
		y, h = min(y, y + h), abs(h)
		# for each corner: the start of its arc, its center, its end; a line goes from an arc to the next one
		corners = [
			((x + w - r, y), (x + w - r, y + r), (x + w, y + r)),
			((x + w, y + h - r), (x + w - r, y + h - r), (x + w - r, y + h)),
			((x + r, y + h), (x + r, y + h - r), (x, y + h - r)),
			((x, y + r), (x + r, y + r), (x + r, y))]
		for i, (start, center, stop) in enumerate(corners):
			previous = corners[i - 1][2]
			# a side shortened to nothing (radius of half a side) has no line
			if abs(previous[0] - start[0]) + abs(previous[1] - start[1]) > 1e-9:
				self.core.line(previous[0], previous[1], start[0], start[1])
			self.core.arc(start[0], start[1], center[0], center[1], stop[0], stop[1], False)
