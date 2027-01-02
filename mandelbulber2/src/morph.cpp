/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2015-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Sebastian Jennen (jenzebas@gmail.com), Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * Class to interpolate parameters for animation
 *
 * cMorph contains all methods to prepare parameters for interpolation and
 * interpolate them with different interpolation techniques.
 */

#include "morph.hpp"

#include <QDebug>

#include "color_gradient.h"
#include "common_math.h"

namespace
{
// value on the straight line through vAdj and vEnd, t end segment lengths beyond vEnd
double ExtrapolatedValue(double vEnd, double vAdj, double t, bool angular)
{
	double delta = vEnd - vAdj;
	if (angular)
	{
		// shortest way around the circle
		while (delta > 180.0)
			delta -= 360.0;
		while (delta < -180.0)
			delta += 360.0;
	}
	return vEnd + t * delta;
}

CVector3 ExtrapolatedValue(const CVector3 &vEnd, const CVector3 &vAdj, double t, bool angular)
{
	return CVector3(ExtrapolatedValue(vEnd.x, vAdj.x, t, angular),
		ExtrapolatedValue(vEnd.y, vAdj.y, t, angular), ExtrapolatedValue(vEnd.z, vAdj.z, t, angular));
}

CVector4 ExtrapolatedValue(const CVector4 &vEnd, const CVector4 &vAdj, double t, bool angular)
{
	return CVector4(ExtrapolatedValue(vEnd.x, vAdj.x, t, angular),
		ExtrapolatedValue(vEnd.y, vAdj.y, t, angular), ExtrapolatedValue(vEnd.z, vAdj.z, t, angular),
		ExtrapolatedValue(vEnd.w, vAdj.w, t, angular));
}

sRGB ExtrapolatedValue(const sRGB &vEnd, const sRGB &vAdj, double t, bool angular)
{
	auto component = [t, angular](int end, int adj)
	{ return int(qBound(0.0, round(ExtrapolatedValue(end, adj, t, angular)), 65535.0)); };
	return sRGB(component(vEnd.R, vAdj.R), component(vEnd.G, vAdj.G), component(vEnd.B, vAdj.B));
}

// replaces repeated end values with linearly extrapolated phantom points
template <typename T>
void ExtrapolateEnds(
	T *v, const cMorph::sEndExtrapolation *ext, int count, bool enabled, bool angular)
{
	if (!enabled) return;
	for (int s = 0; s < count; s++)
	{
		if (ext[s].endSlot >= 0)
			v[s] = ExtrapolatedValue(v[ext[s].endSlot], v[ext[s].adjSlot], ext[s].t, angular);
	}
}
} // namespace

cMorph::cMorph()
{
	listSize = 6;
	interpolationAccelerator = gsl_interp_accel_alloc();
	splineAkima = gsl_spline_alloc(gsl_interp_akima, size_t(listSize));
	splineCubic = gsl_spline_alloc(gsl_interp_cspline, size_t(listSize));
	splineSteffen = gsl_spline_alloc(gsl_interp_steffen, size_t(listSize));
}

cMorph::~cMorph()
{
	gsl_spline_free(splineAkima);
	gsl_spline_free(splineCubic);
	gsl_spline_free(splineSteffen);
	gsl_interp_accel_free(interpolationAccelerator);
	splineAkima = nullptr;
	splineCubic = nullptr;
	splineSteffen = nullptr;
	interpolationAccelerator = nullptr;
}

cMorph::cMorph(const cMorph &source)
{
	splineAkima = nullptr;
	splineCubic = nullptr;
	splineSteffen = nullptr;
	interpolationAccelerator = nullptr;
	*this = source;
}

cMorph &cMorph::operator=(const cMorph &source)
{
	if (this != &source)
	{
		listSize = source.listSize;
		extrapolateEnds = source.extrapolateEnds;
		interpolationAccelerator = gsl_interp_accel_alloc();
		splineAkima = gsl_spline_alloc(gsl_interp_akima, size_t(listSize));
		splineCubic = gsl_spline_alloc(gsl_interp_cspline, size_t(listSize));
		splineSteffen = gsl_spline_alloc(gsl_interp_steffen, size_t(listSize));
		dataSets = source.dataSets;
	}
	return *this;
}

void cMorph::AddData(const int keyFrame, const int noOfSubFrames, const cOneParameter &val)
{
	for (int i = 0; i < noOfSubFrames; i++)
	{
		frameIndices.append(QPair<int, double>(keyFrame, double(i) / noOfSubFrames));
	}

	int key = findInMorph(keyFrame);
	if (key != -1) return;
	sMorphParameter mVal(keyFrame, noOfSubFrames, val);
	dataSets.append(mVal);

	// FIXME this code will be removed. The cache will contain all keyframes
	//	if (dataSets.size() > listSize)
	//	{
	//		dataSets.removeFirst();
	//	}
}

int cMorph::findInMorph(const int keyframe)
{
	for (int i = 0; i < dataSets.size(); i++)
	{
		if (dataSets[i].keyframe == keyframe)
		{
			return i;
		}
	}
	return -1;
}

cOneParameter cMorph::Interpolate(int frameIndex)
{
	int keyframe = frameIndices[frameIndex].first;
	double factor = frameIndices[frameIndex].second;

	int key = findInMorph(keyframe);
	if (key == -1) return dataSets[0].parameter;
	if (dataSets[key].parameter.GetValueType() == typeBool)
	{
		return None(key);
	}

	switch (dataSets[0].parameter.GetMorphType())
	{
		case morphNone: return None(key);
		case morphLinear: return Linear(key, factor, false);
		case morphLinearAngle: return Linear(key, factor, true);
		case morphCatMullRom: return CatmullRom(key, factor, false);
		case morphCatMullRomAngle: return CatmullRom(key, factor, true);
		case morphAkima: return Spline(key, factor, gslSplineAkima, false);
		case morphAkimaAngle: return Spline(key, factor, gslSplineAkima, true);
		case morphCubic: return Spline(key, factor, gslSplineCubic, false);
		case morphCubicAngle: return Spline(key, factor, gslSplineCubic, true);
		case morphSteffen: return Spline(key, factor, gslSplineSteffen, false);
		case morphSteffenAngle: return Spline(key, factor, gslSplineSteffen, true);
		default: return None(key);
	}
}

cOneParameter cMorph::None(const int key) const
{
	return dataSets[key].parameter;
}

cOneParameter cMorph::Linear(const int key, const double factor, const bool angular)
{
	int k1, k2;
	if (key == dataSets.size() - 1) return dataSets[key].parameter;

	cOneParameter interpolated = dataSets[key].parameter;
	cMultiVal val;

	k1 = key;
	k2 = key + 1;

	switch (dataSets[key].parameter.GetValueType())
	{
		case typeNull:
		case typeBool: return None(key);

		case typeString:
		{
			if (interpolated.IsGradient())
			{
				QString v1, v2;
				QString out;
				dataSets[k1].parameter.GetMultiVal(valueActual).Get(v1);
				dataSets[k2].parameter.GetMultiVal(valueActual).Get(v2);
				cColorGradient g[2];
				cColorGradient outG;
				outG.DeleteAll();

				g[0].SetColorsFromString(v1);
				g[1].SetColorsFromString(v2);
				int maxGradient = qMax(g[0].GetNumberOfColors(), g[1].GetNumberOfColors());
				for (int i = 0; i < maxGradient; i++)
				{
					double pos = LinearInterpolate(
						factor, g[0].GetPositionByIndex(i), g[1].GetPositionByIndex(i), angular);
					sRGB color;
					color.R = LinearInterpolate(
						factor, g[0].GetColorByIndex(i).R, g[1].GetColorByIndex(i).R, angular);
					color.G = LinearInterpolate(
						factor, g[0].GetColorByIndex(i).G, g[1].GetColorByIndex(i).G, angular);
					color.B = LinearInterpolate(
						factor, g[0].GetColorByIndex(i).B, g[1].GetColorByIndex(i).B, angular);
					outG.AddColor(color, pos);
				}
				out = outG.GetColorsAsString();
				val.Store(out);
			}
			else
			{
				val = dataSets[key].parameter.GetMultiVal(valueActual);
			}
			break;
		}
		case typeDouble:
		case typeInt:
		{
			double v1, v2;
			dataSets[k1].parameter.GetMultiVal(valueActual).Get(v1);
			dataSets[k2].parameter.GetMultiVal(valueActual).Get(v2);
			val.Store(LinearInterpolate(factor, v1, v2, angular));
			break;
		}
		case typeRgb:
		{
			sRGB v1, v2;
			dataSets[k1].parameter.GetMultiVal(valueActual).Get(v1);
			dataSets[k2].parameter.GetMultiVal(valueActual).Get(v2);
			val.Store(sRGB(int(LinearInterpolate(factor, v1.R, v2.R, angular)),
				int(LinearInterpolate(factor, v1.G, v2.G, angular)),
				int(LinearInterpolate(factor, v1.B, v2.B, angular))));
			break;
		}
		case typeVector3:
		{
			CVector3 v1, v2;
			dataSets[k1].parameter.GetMultiVal(valueActual).Get(v1);
			dataSets[k2].parameter.GetMultiVal(valueActual).Get(v2);
			val.Store(CVector3(LinearInterpolate(factor, v1.x, v2.x, angular),
				LinearInterpolate(factor, v1.y, v2.y, angular),
				LinearInterpolate(factor, v1.z, v2.z, angular)));
			break;
		}
		case typeVector4:
		{
			CVector4 v1, v2;
			dataSets[k1].parameter.GetMultiVal(valueActual).Get(v1);
			dataSets[k2].parameter.GetMultiVal(valueActual).Get(v2);
			val.Store(CVector4(LinearInterpolate(factor, v1.x, v2.x, angular),
				LinearInterpolate(factor, v1.y, v2.y, angular),
				LinearInterpolate(factor, v1.z, v2.z, angular),
				LinearInterpolate(factor, v1.w, v2.w, angular)));
			break;
		}
	}

	interpolated.SetMultiVal(val, valueActual);
	return interpolated;
}

// Finds the slots of the interpolation window which lie before the first or after the last
// keyframe (firstKey, lastKey). keySlot is the slot of 'key', x[] the positions of the slots.
// Returns false when there is nothing to extrapolate.
bool cMorph::PrepareEndExtrapolation(int key, int keySlot, int count, const double *x, int firstKey,
	int lastKey, sEndExtrapolation *out) const
{
	if (!extrapolateEnds || lastKey <= firstKey) return false;

	bool any = false;
	for (int s = 0; s < count; s++)
	{
		const int virtualKey = key + s - keySlot;
		if (virtualKey < firstKey)
		{
			out[s].endSlot = keySlot + firstKey - key;
			out[s].adjSlot = out[s].endSlot + 1;
		}
		else if (virtualKey > lastKey)
		{
			out[s].endSlot = keySlot + lastKey - key;
			out[s].adjSlot = out[s].endSlot - 1;
		}
		else
		{
			continue;
		}
		const double xEnd = x[out[s].endSlot];
		out[s].t = (x[s] - xEnd) / (xEnd - x[out[s].adjSlot]);
		any = true;
	}
	return any;
}

cOneParameter cMorph::CatmullRom(int const key, double const factor, bool const angular)
{
	int k[4];

	if (key >= 1)
		k[0] = key - 1;
	else
		k[0] = key;

	if (key < dataSets.size())
		k[1] = key;
	else
		k[1] = dataSets.size() - 1;

	if (key < dataSets.size() - 1)
		k[2] = key + 1;
	else
		k[2] = dataSets.size() - 1;

	if (key < dataSets.size() - 2)
		k[3] = key + 2;
	else
		k[3] = dataSets.size() - 1;

	const double xSlots[4] = {0.0, 1.0, 2.0, 3.0};
	sEndExtrapolation ext[4];
	const bool extrapolate = PrepareEndExtrapolation(key, 1, 4, xSlots, 0, dataSets.size() - 1, ext);

	cOneParameter interpolated = dataSets[key].parameter;
	cMultiVal val;

	switch (dataSets[key].parameter.GetValueType())
	{
		case typeNull:
		case typeBool: return None(key);

		case typeString:
		{
			if (interpolated.IsGradient())
			{
				QString v[4];
				cColorGradient g[4];
				QString out;
				cColorGradient outG;
				outG.DeleteAll();

				for (int ds = 0; ds < 4; ds++)
				{
					dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
					g[ds].SetColorsFromString(v[ds]);
				}

				int maxGradient = qMax(g[0].GetNumberOfColors(), g[1].GetNumberOfColors());
				for (int i = 0; i < maxGradient; i++)
				{
					double pos = qBound(0.0,
						CatmullRomInterpolate(factor, g[0].GetPositionByIndex(i), g[1].GetPositionByIndex(i),
							g[2].GetPositionByIndex(i), g[3].GetPositionByIndex(i), angular),
						1.0);

					sRGB color;
					color.R = qBound(0,
						int(CatmullRomInterpolate(factor, g[0].GetColorByIndex(i).R, g[1].GetColorByIndex(i).R,
							g[2].GetColorByIndex(i).R, g[3].GetColorByIndex(i).R, angular)),
						255);
					color.G = qBound(0,
						int(CatmullRomInterpolate(factor, g[0].GetColorByIndex(i).G, g[1].GetColorByIndex(i).G,
							g[2].GetColorByIndex(i).G, g[3].GetColorByIndex(i).G, angular)),
						255);
					color.B = qBound(0,
						int(CatmullRomInterpolate(factor, g[0].GetColorByIndex(i).B, g[1].GetColorByIndex(i).B,
							g[2].GetColorByIndex(i).B, g[3].GetColorByIndex(i).B, angular)),
						255);

					outG.AddColor(color, pos);
				}
				out = outG.GetColorsAsString();
				val.Store(out);
			}
			else
			{
				val = dataSets[key].parameter.GetMultiVal(valueActual);
			}
			break;
		}

		case typeDouble:
		case typeInt:
		{
			double v[4];
			for (int ds = 0; ds < 4; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 4, extrapolate, angular);
			val.Store(CatmullRomInterpolate(factor, v[0], v[1], v[2], v[3], angular));
			break;
		}
		case typeRgb:
		{
			sRGB v[4];
			for (int ds = 0; ds < 4; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 4, extrapolate, angular);
			val.Store(sRGB(int(CatmullRomInterpolate(factor, v[0].R, v[1].R, v[2].R, v[3].R, angular)),
				int(CatmullRomInterpolate(factor, v[0].G, v[1].G, v[2].G, v[3].G, angular)),
				int(CatmullRomInterpolate(factor, v[0].B, v[1].B, v[2].B, v[3].B, angular))));
			break;
		}
		case typeVector3:
		{
			CVector3 v[4];
			for (int ds = 0; ds < 4; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 4, extrapolate, angular);
			val.Store(CVector3(CatmullRomInterpolate(factor, v[0].x, v[1].x, v[2].x, v[3].x, angular),
				CatmullRomInterpolate(factor, v[0].y, v[1].y, v[2].y, v[3].y, angular),
				CatmullRomInterpolate(factor, v[0].z, v[1].z, v[2].z, v[3].z, angular)));
			break;
		}
		case typeVector4:
		{
			CVector4 v[4];
			for (int ds = 0; ds < 4; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 4, extrapolate, angular);
			val.Store(CVector4(CatmullRomInterpolate(factor, v[0].x, v[1].x, v[2].x, v[3].x, angular),
				CatmullRomInterpolate(factor, v[0].y, v[1].y, v[2].y, v[3].y, angular),
				CatmullRomInterpolate(factor, v[0].z, v[1].z, v[2].z, v[3].z, angular),
				CatmullRomInterpolate(factor, v[0].w, v[1].w, v[2].w, v[3].w, angular)));
			break;
		}
	}

	interpolated.SetMultiVal(val, valueActual);
	return interpolated;
}

cOneParameter cMorph::Spline(
	int const key, double const factor, gslSplineType type, bool const angular)
{
	// A keyframe with 0 frames is at the same position as the next one, so the value jumps there.
	// The keyframes behind such a jump are not used, the same as behind the ends of the animation.
	const int lastDataSet = dataSets.size() - 1;
	int firstKey = key;
	while (firstKey > 0 && dataSets[firstKey - 1].numberOfSubFrames > 0)
		firstKey--;
	int lastKey = qMin(key + 1, lastDataSet);
	while (lastKey < lastDataSet && dataSets[lastKey].numberOfSubFrames > 0)
		lastKey++;

	int k[6];
	for (int i = 0; i < 6; i++)
		k[i] = qBound(firstKey, key + i - 2, lastKey);

	const double baseFramesPerKeyframe = qMax(1, dataSets[k[2]].numberOfSubFrames);
	const auto frames = [&](int index)
	{
		const int numberOfFrames = dataSets[k[index]].numberOfSubFrames;
		return numberOfFrames > 0 ? double(numberOfFrames) : baseFramesPerKeyframe;
	};
	double x[6];

	x[2] = 0.0;
	x[3] = 1.0;
	x[4] = x[3] + frames(3) / baseFramesPerKeyframe;
	x[5] = x[4] + frames(4) / baseFramesPerKeyframe;

	x[1] = x[2] - frames(1) / baseFramesPerKeyframe;
	x[0] = x[1] - frames(0) / baseFramesPerKeyframe;

	// double x[] = {-2, -1, 0, 1, 2, 3};

	sEndExtrapolation ext[6];
	const bool extrapolate = PrepareEndExtrapolation(key, 2, 6, x, firstKey, lastKey, ext);

	cOneParameter interpolated = dataSets[key].parameter;
	cMultiVal val;

	switch (dataSets[key].parameter.GetValueType())
	{
		case typeNull:
		case typeBool: return None(key);

		case typeString:
		{
			if (interpolated.IsGradient())
			{
				QString v[6];
				cColorGradient g[6];
				QString out;
				cColorGradient outG;
				outG.DeleteAll();

				for (int ds = 0; ds < 6; ds++)
				{
					dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
					g[ds].SetColorsFromString(v[ds]);
				}

				int maxGradient = qMax(g[0].GetNumberOfColors(), g[1].GetNumberOfColors());
				for (int i = 0; i < maxGradient; i++)
				{
					double pos = qBound(0.0,
						GslSplineInterpolate(factor, x, g[0].GetPositionByIndex(i), g[1].GetPositionByIndex(i),
							g[2].GetPositionByIndex(i), g[3].GetPositionByIndex(i), g[4].GetPositionByIndex(i),
							g[5].GetPositionByIndex(i), type, angular),
						1.0);

					sRGB color;
					color.R = qBound(0,
						int(GslSplineInterpolate(factor, x, g[0].GetColorByIndex(i).R,
							g[1].GetColorByIndex(i).R, g[2].GetColorByIndex(i).R, g[3].GetColorByIndex(i).R,
							g[4].GetColorByIndex(i).R, g[5].GetColorByIndex(i).R, type, angular)),
						255);
					color.G = qBound(0,
						int(GslSplineInterpolate(factor, x, g[0].GetColorByIndex(i).G,
							g[1].GetColorByIndex(i).G, g[2].GetColorByIndex(i).G, g[3].GetColorByIndex(i).G,
							g[4].GetColorByIndex(i).G, g[5].GetColorByIndex(i).G, type, angular)),
						255);
					color.B = qBound(0,
						int(GslSplineInterpolate(factor, x, g[0].GetColorByIndex(i).B,
							g[1].GetColorByIndex(i).B, g[2].GetColorByIndex(i).B, g[3].GetColorByIndex(i).B,
							g[4].GetColorByIndex(i).B, g[5].GetColorByIndex(i).B, type, angular)),
						255);

					outG.AddColor(color, pos);
				}
				out = outG.GetColorsAsString();
				val.Store(out);
			}
			else
			{
				val = dataSets[key].parameter.GetMultiVal(valueActual);
			}
			break;
		}

		case typeDouble:
		case typeInt:
		{
			double v[6];
			for (int ds = 0; ds < 6; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 6, extrapolate, angular);

			val.Store(GslSplineInterpolate(factor, x, v[0], v[1], v[2], v[3], v[4], v[5], type, angular));
			break;
		}
		case typeRgb:
		{
			sRGB v[6];
			for (int ds = 0; ds < 6; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 6, extrapolate, angular);

			val.Store(sRGB(int(GslSplineInterpolate(
											 factor, x, v[0].R, v[1].R, v[2].R, v[3].R, v[4].R, v[5].R, type, angular)),
				int(GslSplineInterpolate(
					factor, x, v[0].G, v[1].G, v[2].G, v[3].G, v[4].G, v[5].G, type, angular)),
				int(GslSplineInterpolate(
					factor, x, v[0].B, v[1].B, v[2].B, v[3].B, v[4].B, v[5].B, type, angular))));
			break;
		}
		case typeVector3:
		{
			CVector3 v[6];
			for (int ds = 0; ds < 6; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 6, extrapolate, angular);

			val.Store(CVector3(GslSplineInterpolate(factor, x, v[0].x, v[1].x, v[2].x, v[3].x, v[4].x,
													 v[5].x, type, angular),
				GslSplineInterpolate(
					factor, x, v[0].y, v[1].y, v[2].y, v[3].y, v[4].y, v[5].y, type, angular),
				GslSplineInterpolate(
					factor, x, v[0].z, v[1].z, v[2].z, v[3].z, v[4].z, v[5].z, type, angular)));
			break;
		}
		case typeVector4:
		{
			CVector4 v[6];
			for (int ds = 0; ds < 6; ds++)
				dataSets[k[ds]].parameter.GetMultiVal(valueActual).Get(v[ds]);
			ExtrapolateEnds(v, ext, 6, extrapolate, angular);
			val.Store(CVector4(GslSplineInterpolate(factor, x, v[0].x, v[1].x, v[2].x, v[3].x, v[4].x,
													 v[5].x, type, angular),
				GslSplineInterpolate(
					factor, x, v[0].y, v[1].y, v[2].y, v[3].y, v[4].y, v[5].y, type, angular),
				GslSplineInterpolate(
					factor, x, v[0].z, v[1].z, v[2].z, v[3].z, v[4].z, v[5].z, type, angular),
				GslSplineInterpolate(
					factor, x, v[0].w, v[1].w, v[2].w, v[3].w, v[4].w, v[5].w, type, angular)));
			break;
		}
	}

	interpolated.SetMultiVal(val, valueActual);
	return interpolated;
}

double cMorph::LinearInterpolate(const double factor, double v1, double v2, bool const angular)
{
	if (angular)
	{
		QList<double *> vals;
		vals << &v1 << &v2;
		NearestNeighbourAngle(vals);
	}
	double value = v1 + ((v2 - v1) * factor);
	if (angular)
	{
		return LimitAngle(value);
	}
	else
	{
		return value;
	}
}

double cMorph::CatmullRomInterpolate(
	const double factor, double v1, double v2, double v3, double v4, const bool angular)
{
	if (angular)
	{
		QList<double *> vals;
		vals << &v1 << &v2 << &v3 << &v4;
		NearestNeighbourAngle(vals);
	}

	double factor2 = factor * factor;
	double factor3 = factor2 * factor;

	bool logarithmic = false;
	bool negative = false;
	if ((v1 > 0 && v2 > 0 && v3 > 0 && v4 > 0) || (v1 < 0 && v2 < 0 && v3 < 0 && v4 < 0))
	{
		if (v1 < 0) negative = true;
		double average = (v1 + v2 + v3 + v4) / 4.0;
		if (average > 0)
		{
			double deviation = (fabs(v2 - v1) + fabs(v3 - v2) + fabs(v4 - v3)) / average;
			if (deviation > 0.1)
			{
				v1 = log(fabs(v1));
				v2 = log(fabs(v2));
				v3 = log(fabs(v3));
				v4 = log(fabs(v4));
				logarithmic = true;
			}
		}
	}
	double value = 0.5
								 * ((2 * v2) + (-v1 + v3) * factor + (2 * v1 - 5 * v2 + 4 * v3 - v4) * factor2
										+ (-v1 + 3 * v2 - 3 * v3 + v4) * factor3);
	if (logarithmic)
	{
		if (negative)
			value = -exp(value);
		else
			value = exp(value);
	}
	if (value > 1e20) value = 1e20;
	if (value < -1e20) value = 1e20;
	if (fabs(value) < 1e-20) value = 0.0;

	if (angular)
	{
		return LimitAngle(value);
	}
	else
	{
		return value;
	}
}

double cMorph::GslSplineInterpolate(const double factor, const double domain[6], double v1,
	double v2, double v3, double v4, double v5, double v6, gslSplineType type,
	const bool angular) const
{
	if (angular)
	{
		QList<double *> vals;
		vals << &v1 << &v2 << &v3 << &v4 << &v5 << &v6;
		NearestNeighbourAngle(vals);
	}

	double y[] = {v1, v2, v3, v4, v5, v6};
	// more information: http://www.alglib.net/interpolation/spline3.php

	double value = 0.0;
	switch (type)
	{
		case gslSplineAkima:
		{
			gsl_spline_init(splineAkima, domain, y, size_t(listSize));
			value = gsl_spline_eval(splineAkima, factor, interpolationAccelerator);
			break;
		}
		case gslSplineCubic:
		{
			gsl_spline_init(splineCubic, domain, y, size_t(listSize));
			value = gsl_spline_eval(splineCubic, factor, interpolationAccelerator);
			break;
		}
		case gslSplineSteffen:
		{
			gsl_spline_init(splineSteffen, domain, y, size_t(listSize));
			value = gsl_spline_eval(splineSteffen, factor, interpolationAccelerator);
			break;
		}
		default: value = 0.0; break;
	}

	if (angular)
	{
		return LimitAngle(value);
	}
	else
	{
		return value;
	}
}

void cMorph::NearestNeighbourAngle(QList<double *> vals)
{
	// modify angles, so that each successive value is not more than 180deg (absolute)
	// away from last value
	// before execution of NearestNeighbourAngle two consecutive angles in vals shall not be
	// more than 360 degrees apart

	int deltaCircle = 0;
	for (int i = 1; i < vals.size(); i++)
	{
		double newVal = *vals[i] + deltaCircle;
		if (fabs(newVal - *vals[i - 1]) > 180.0)
		{
			// need to adjust next angle
			deltaCircle += newVal < *vals[i - 1] ? 360 : -360;
		}
		*vals[i] += deltaCircle;
	}
}
