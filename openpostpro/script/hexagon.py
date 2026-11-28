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

# Hexagon: a closed regular polygon with 6 sides, centered on the mouse. Radius is the distance from the center to a corner.

import math
import geom

# A regular polygon around the position of the mouse, its first corner at the right (the file keeps its first name: hexagon).

class Cadscript:
	KEYS = ['radius', 'sides']

	def __init__(self):
		self.radius = 50.0
		self.sides = 6

		self.en_us = {'description': 'Regular polygon', 'radius': 'Radius', 'sides': 'Sides',
			'invalid': 'A polygon needs at least 3 sides and a radius above 0.'}
		self.fr_fr = {'description': 'Polygone régulier', 'radius': 'Rayon', 'sides': 'Côtés',
			'invalid': 'Un polygone demande au moins 3 côtés et un rayon supérieur à 0.'}
		self.es_es = {'description': 'Polígono regular', 'radius': 'Radio', 'sides': 'Lados',
			'invalid': 'Un polígono necesita al menos 3 lados y un radio mayor que 0.'}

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
		if index == 0:
			self.radius = float(val)
		else:
			self.sides = int(float(val))

	def run(self):
		if self.sides < 3 or self.sides > 1000 or self.radius <= 0:
			self.core.message(self.lang['invalid'], self.lang['description'])
			return
		center = (self.core.mouse_x, self.core.mouse_y)
		first = (center[0] + self.radius, center[1])
		points = [geom.rotate(first, center, 360.0 * i / self.sides) for i in range(self.sides)]
		points.append(points[0])		# closed
		self.core.polyline(points, 'polyline')
