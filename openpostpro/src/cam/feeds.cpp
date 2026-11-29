// OpenPostPro - www.rebisway.com - contact@rebisway.com
// Copyright (C) 2024-2026 Thomas Gourgnier
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU Affero General Public License as
// published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
#include "feeds.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace feeds
{
	const double diameters[4] = { 3.0, 6.0, 12.0, 20.0 };

	// fz for 3, 6, 12 and 20 mm. The ratio of the pass is for a slot at full width: it is smaller for the hard materials.
	const std::vector<FeedMaterial>& materials()
	{
		static const std::vector<FeedMaterial> table =
		{
			{ "ALUMINIUM",  250, { 0.020, 0.050, 0.080, 0.100 }, 0.50, 0.4, CoolingType::Mist },
			{ "BRASS",      150, { 0.015, 0.040, 0.070, 0.090 }, 0.50, 0.4, CoolingType::None },
			{ "STEEL",      100, { 0.010, 0.030, 0.050, 0.070 }, 0.25, 0.3, CoolingType::Flood },
			{ "STAINLESS",   60, { 0.008, 0.020, 0.040, 0.050 }, 0.20, 0.3, CoolingType::Flood },
			{ "HARDWOOD",   300, { 0.030, 0.070, 0.120, 0.150 }, 1.00, 0.5, CoolingType::None },
			{ "SOFTWOOD",   400, { 0.040, 0.090, 0.150, 0.180 }, 1.00, 0.5, CoolingType::None },
			{ "MDF",        350, { 0.040, 0.090, 0.150, 0.180 }, 1.00, 0.5, CoolingType::None },
			{ "PLASTIC",    250, { 0.030, 0.060, 0.100, 0.120 }, 0.50, 0.4, CoolingType::None },
		};
		return table;
	}

	double feed_per_tooth(const FeedMaterial& material, double diameter)
	{
		if (diameter <= diameters[0])
			return material.fz[0];
		for (int i = 1; i < 4; i++)
			if (diameter <= diameters[i])
			{
				double t = (diameter - diameters[i - 1]) / (diameters[i] - diameters[i - 1]);
				return material.fz[i - 1] + (material.fz[i] - material.fz[i - 1]) * t;
			}
		return material.fz[3];
	}

	Result compute(const FeedMaterial& material, double diameter, int flutes, double max_rpm)
	{
		Result r;
		if (diameter <= 0 || flutes <= 0)
			return r;
		double n = material.cutting_speed * 1000.0 / (glm::pi<double>() * diameter);
		if (max_rpm > 0 && n > max_rpm)
		{
			n = max_rpm;
			r.limited = true;
		}
		r.spindle_speed = std::round(n);
		r.feed = std::round(n * flutes * feed_per_tooth(material, diameter));
		r.plunge_feed = std::round(r.feed * material.plunge_ratio);
		r.pass = std::round(diameter * material.pass_ratio * 100.0) / 100.0;
		r.cooling = material.cooling;
		return r;
	}

	void apply(const Result& result, Tool& tool)
	{
		tool.spindle_speed = result.spindle_speed;
		tool.feed = result.feed;
		tool.plunge_feed = result.plunge_feed;
		tool.pass = result.pass;
		tool.cooling = result.cooling;
	}
}
