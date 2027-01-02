/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * cFlightKeyframeValues - takes the values of a keyframe animation for the frames of a recorded
 * flight
 */

#include "flight_keyframe_values.hpp"

#include <QStringList>

#include "animation_frames.hpp"
#include "fractal_container.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"

bool cFlightKeyframeValues::IsAnimationAvailable() const
{
	return keyframes && keyframes->GetNumberOfFrames() > 1;
}

void cFlightKeyframeValues::Prepare(std::shared_ptr<cParameterContainer> params) const
{
	keyframes->SetLooped(
		params->Get<bool>("keyframe_animation_loop") && keyframes->GetNumberOfFrames() > 2);
	keyframes->ClearMorphCache();
	keyframes->UpdateFramesIndexesTable();
	keyframes->RefreshAllAudioTracks(params);
}

bool cFlightKeyframeValues::IsSetByFlight(
	const QString &containerName, const QString &parameterName)
{
	static const QStringList names(
		{"camera", "target", "camera_top", "camera_rotation", "camera_distance_to_target",
			"flight_movement_speed_vector", "flight_rotation_speed_vector", "frame_no"});
	return containerName == "main" && names.contains(parameterName);
}

void cFlightKeyframeValues::AddParametersToFlight(
	std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractal) const
{
	for (const auto &parameter : keyframes->GetListOfUsedParameters())
	{
		if (IsSetByFlight(parameter.containerName, parameter.parameterName)) continue;
		if (flightFrames->IndexOnList(parameter.parameterName, parameter.containerName) >= 0) continue;
		flightFrames->AddAnimatedParameter(
			parameter.containerName + "_" + parameter.parameterName, params, fractal);
	}
}

void cFlightKeyframeValues::SetValuesForFrame(int frameIndex,
	std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractal) const
{
	const int numberOfFrames = keyframes->GetTotalNumberOfFrames();
	if (numberOfFrames < 1) return;
	const bool looped =
		params->Get<bool>("keyframe_animation_loop") && keyframes->GetNumberOfFrames() > 2;
	const int keyframeAnimationIndex =
		looped ? frameIndex % numberOfFrames : qMin(frameIndex, numberOfFrames - 1);

	const cAnimationFrames::sAnimationFrame frame =
		keyframes->GetInterpolatedFrame(keyframeAnimationIndex, params, fractal);
	for (const auto &parameter : keyframes->GetListOfUsedParameters())
	{
		if (IsSetByFlight(parameter.containerName, parameter.parameterName)) continue;
		// a value which isn't recorded would be missing when the flight is rendered
		if (flightFrames->IndexOnList(parameter.parameterName, parameter.containerName) < 0) continue;
		const std::shared_ptr<cParameterContainer> container =
			cAnimationFrames::ContainerSelector(parameter.containerName, params, fractal);
		if (!container) continue;
		container->SetFromOneParameter(parameter.parameterName,
			frame.parameters.GetAsOneParameter(parameter.containerName + "_" + parameter.parameterName));
	}
}
