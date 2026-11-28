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

# An oblong hole (two half circles and two lines) centered on the position of the mouse. The length is the overall one.
import math

class Cadscript:
	KEYS = ['radius', 'length', 'angle']

	def __init__(self):
		self.radius = 10.0
		self.length = 100.0
		self.angle = 0.0

		self.en_us = {'description': 'Oblong', 'radius': 'Radius', 'length': 'Overall length', 'angle': 'Angle (degrees)',
			'invalid': 'The radius must be above 0 and the length above twice the radius.'}
		self.fr_fr = {'description': 'Oblong', 'radius': 'Rayon', 'length': 'Longueur hors tout', 'angle': 'Angle (degrés)',
			'invalid': 'Le rayon doit être supérieur à 0 et la longueur supérieure à deux fois le rayon.'}
		self.es_es = {'description': 'Oblongo', 'radius': 'Radio', 'length': 'Longitud total', 'angle': 'Ángulo (grados)',
			'invalid': 'El radio debe ser mayor que 0 y la longitud mayor que dos veces el radio.'}

		self.Language = {'en-us': self.en_us, 'fr-fr': self.fr_fr, 'es-es': self.es_es}

	def set_language(self, value):
		self.lang = self.Language.get(value, self.en_us)	# unknown language: English

	def get_description(self):
		return self.lang['description']

	def get_category(self):
		return 'generation'

	# set the reference to the cad core object, do not modify
	def set_core(self, value):
		self.core = value

	def get_properties_count(self):
		return len(self.KEYS)

	def get_property_key(self, index):
		return self.KEYS[index]

	def get_property_description(self, index):
		return self.lang[self.KEYS[index]]

	def get_property(self, index):
		return getattr(self, self.KEYS[index])

	def set_property(self, index, val):
		setattr(self, self.KEYS[index], float(val))

	def run(self):
		r = self.radius
		if r <= 0 or self.length <= 2 * r:
			self.core.message(self.lang['invalid'], self.lang['description'])
			return
		half = self.length / 2 - r		# from the middle to the center of an end
		c = math.cos(math.radians(self.angle))
		s = math.sin(math.radians(self.angle))

		def at(x, y):
			return (self.core.mouse_x + x * c - y * s, self.core.mouse_y + x * s + y * c)

		def arc(start, center, stop):
			self.core.arc(start[0], start[1], center[0], center[1], stop[0], stop[1], True)

		def line(start, stop):
			self.core.line(start[0], start[1], stop[0], stop[1])

		arc(at(-half, -r), at(-half, 0), at(-half, r))
		line(at(-half, r), at(half, r))
		arc(at(half, r), at(half, 0), at(half, -r))
		line(at(half, -r), at(-half, -r))
