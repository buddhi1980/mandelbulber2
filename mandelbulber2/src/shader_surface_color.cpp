/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * cRenderWorker::SurfaceColour method - calculates color of fractal surface
 */
#include "compute_fractal.hpp"
#include "fractparams.hpp"
#include "render_data.hpp"
#include "render_worker.hpp"
#include "write_log.hpp"

#include <atomic>

// Returns the index of the fractal sequence which gives the color of the primitive, or -1 when it
// has the plain color of its material. fractalPoint is set to the point in the space of the
// fractal.
int cRenderWorker::ColorSequenceOfPrimitive(
	int objectId, CVector3 point, CVector3 *fractalPoint) const
{
	int sequence = -1;
	for (const cObjectsTree::sNodeDataForRendering &node : data->nodesDataForRendering)
	{
		if (node.type == enumNodeType::primitive && node.internalObjectId == objectId)
		{
			sequence = node.hybridSequenceIndex;
			break;
		}
	}
	if (sequence < 0) return -1;

	for (const cObjectsTree::sNodeDataForRendering &node : data->nodesDataForRendering)
	{
		if ((node.type == enumNodeType::fractal || node.type == enumNodeType::hybrid)
				&& node.hybridSequenceIndex == sequence)
		{
			// the same transformation as in CalculateDistance()
			*fractalPoint = node.worldToLocalMatrix.TransformPoint(point);
			const CVector3 repeat = node.repeat / node.absScale;
			if (repeat.Length() > 0.0) *fractalPoint = fractalPoint->repeatMod(repeat);
			return sequence;
		}
	}
	return -1;
}

sRGBAFloat cRenderWorker::SurfaceColour(
	CVector3 point, const sShaderInputData &input, sGradientsCollection *gradients) const
{
	// all branches below work on input.GetFractalPoint()/input.point through the helpers
	Q_UNUSED(point);
	sRGBAFloat out;

	// The object id comes from the ray marcher. When a ray did not resolve any object, the
	// distance code clamps it to 0 just to keep the value usable, but the identification is
	// not trustworthy in that case. Guard the index (and the material pointer) so a broken
	// hit cannot run outside of the object data array.
	if (input.material == nullptr || input.objectId < 0
			|| input.objectId >= static_cast<int>(data->objectData.size()))
	{
		return out;
	}

	fractal::enumObjectType objectType = data->objectData[input.objectId].objectType;
	CVector3 fractalPoint = input.GetFractalPoint();
	int seqIndex = input.seqIndex;

	// primitive with enabled fractal coloring: its surface gets the color which the fractal has at
	// this point (see setColorSequenceOfPrimitives() in hybrid_fractal_sequences.cpp)
	if (objectType != fractal::objFractal)
	{
		const int colorSequence = ColorSequenceOfPrimitive(input.objectId, input.point, &fractalPoint);
		if (colorSequence >= 0)
		{
			objectType = fractal::objFractal;
			seqIndex = colorSequence;
		}
	}

	switch (objectType)
	{
		case fractal::objFractal:
		{
			sRGBFloat colour(1.0, 1.0, 1.0);
			if (input.material->useColorsFromPalette)
			{
				sFractalIn fractIn(fractalPoint, 0, -1, 4, 0, &params->common, -1, false, input.material);
				sFractalOut fractOut;

				// Fractal coloring needs a real fractal sequence. A hit on a primitive, on
				// an object that got no sequence (empty hybrid) or on a point that resolved
				// to no object at all has seqIndex -1. Skip the iteration in that case:
				// colorIndex stays 0 and the surface is shaded with the first palette entry
				// instead of dereferencing a null sequence.
				const cHybridFractalSequences::sSequence *seq =
					data->hybridFractalSequences.GetSequence(seqIndex);
				if (seq != nullptr)
				{
					Compute<fractal::calcModeColouring>(seq, fractIn, &fractOut);
				}
				else
				{
					// Reported only once per run: this is a scene/identification problem, not
					// something to flood the log with for every pixel.
					static std::atomic<bool> warnedNoSequence(false);
					if (!warnedNoSequence.exchange(true))
					{
						WriteLog(QString("SurfaceColour(): hit object %1 has no fractal sequence "
														 "(seqIndex %2); palette coloring skipped for such points")
											 .arg(input.objectId)
											 .arg(input.seqIndex),
							1);
					}
				}
				double nrCol = fmod(fabs(fractOut.colorIndex), 248.0 * 256.0); // kept for compatibility

				double colorPosition = fmod(
					nrCol / 256.0 / 10.0 * input.material->coloring_speed + input.material->paletteOffset,
					1.0);

				if (input.material->surfaceGradientEnable)
				{
					colour = input.material->gradientSurface.GetColorFloat(colorPosition, false);
					// TODO - smooth mode for gradient
					gradients->surface = colour;
				}
				else
				{
					colour.R = input.material->color.R;
					colour.G = input.material->color.G;
					colour.B = input.material->color.B;
				}

				if (input.material->specularGradientEnable)
				{
					gradients->specular =
						input.material->gradientSpecular.GetColorFloat(colorPosition, false);
				}

				if (input.material->diffuseGradientEnable)
				{
					gradients->diffuse = input.material->gradientDiffuse.GetColorFloat(colorPosition, false);
				}

				if (input.material->luminosityGradientEnable)
				{
					gradients->luminosity =
						input.material->gradientLuminosity.GetColorFloat(colorPosition, false);
				}

				if (input.material->roughnessGradientEnable)
				{
					gradients->roughness =
						input.material->gradientRoughness.GetColorFloat(colorPosition, false);
				}

				if (input.material->reflectanceGradientEnable)
				{
					gradients->reflectance =
						input.material->gradientReflectance.GetColorFloat(colorPosition, false);
				}

				if (input.material->transparencyGradientEnable)
				{
					gradients->trasparency =
						input.material->gradientTransparency.GetColorFloat(colorPosition, false);
				}
			}
			else
			{
				colour.R = input.material->color.R;
				colour.G = input.material->color.G;
				colour.B = input.material->color.B;
			}

			out.R = colour.R;
			out.G = colour.G;
			out.B = colour.B;
			break;
		}

		case fractal::objPlane:
		case fractal::objWater:
		case fractal::objSphere:
		case fractal::objBox:
		case fractal::objRectangle:
		case fractal::objCircle:
		case fractal::objCone:
		case fractal::objTorus:
		case fractal::objCylinder:
		case fractal::objPrism:
		case fractal::objEllipsoid:
		{
			out.R = input.material->color.R;
			out.G = input.material->color.G;
			out.B = input.material->color.B;
			break;
		}
		case fractal::objNone:
		{
			out = sRGBAFloat();
			break;
		}
		default:
		{
			// object type outside of the known enum: fall back to the plain material color
			// instead of returning an uninitialized (transparent black) color
			out.R = input.material->color.R;
			out.G = input.material->color.G;
			out.B = input.material->color.B;
			out.A = 1.0f;
			break;
		}
	};

	return out;
}
