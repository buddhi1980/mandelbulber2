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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com), Sebastian Jennen (jenzebas@gmail.com)
 *
 * Class to store settings for keyframe animation
 *
 * Handles the 2D matrix of the list of parameters / list of frames
 * and exposes functions to modify this matrix. This functionality is
 * derived from the cAnimationFrames class. Additionally this class
 * interpolates sub-frames with the help of the cMorph class.
 */

#include "keyframes.hpp"

#include <algorithm>
#include <utility>

#include <QDebug>

#include "camera_path_interpolation.hpp"

std::shared_ptr<cKeyframes> gKeyframes;

cKeyframes::cKeyframes() : cAnimationFrames() {}

cKeyframes::~cKeyframes()
{
	qDeleteAll(morph);
	morph.clear();
}

cKeyframes::cKeyframes(const cKeyframes &source)
{
	*this = source;
}

cKeyframes &cKeyframes::operator=(const cKeyframes &source)
{
	if (this != &source)
	{
		qDeleteAll(morph);
		morph.clear();
		for (auto i : source.morph)
		{
			morph.append(new cMorph(*i));
		}
	}
	frames = source.frames;
	listOfParameters = source.listOfParameters;
	audioTracks = source.audioTracks;
	keyframesIndexesTable = source.keyframesIndexesTable;
	framesIndexesTable = source.framesIndexesTable;

	return *this;
}

cOneParameter cKeyframes::InterpolateSingleParameter(int morphTableItemIndex, int keyframe,
	const QString &parameterName, const QString &fullParameterName, int subIndex, int frameIndex,
	const std::shared_ptr<cParameterContainer> &params)
{
	// keyframe/subIndex are part of the interface for symmetry with the animation API;
	// this path only needs morphTableItemIndex/fullParameterName/frameIndex
	Q_UNUSED(keyframe);
	Q_UNUSED(subIndex);
	// Prepare the interpolator
	if (morph.size() <= morphTableItemIndex)
	{
		// Append a new morph object if the size of morph is less than or equal to morphTableItemIndex
		morph.append(new cMorph());

		// it cannot be looped if number of frames is less than two.
		if (frames.size() < 3)
		{
			looped = false;
		}

		// non-zero slope at the first and last keyframe (not needed for looped animation)
		if (!looped && params && params->IfExists("keyframe_spline_ends_extrapolate"))
		{
			morph[morphTableItemIndex]->SetExtrapolateEnds(
				params->Get<bool>("keyframe_spline_ends_extrapolate"));
		}

		// Create morph cache (pre-indexed - counting of number of subframes)
		int numberOfSubFrames = 0;
		// Determine the first keyframe index (index for cAnimationFrames) based on whether the
		// animation is looped
		int firstFrameIndex = looped ? frames.size() - 2 : 0;
		// Initialize keyframe index for looped or non-looped animation
		int keyframeIndex = (looped) ? -2 : 0;
		// Store the previous keyframe index
		int previousKeyframeIndex = keyframeIndex;

		// Get the parameter of the first frame
		cOneParameter previousOnePar =
			frames.at(firstFrameIndex).parameters.GetAsOneParameter(fullParameterName);
		// Store the previous frame index (updated in the loop, currently not read back)
		[[maybe_unused]] int previousK = firstFrameIndex;
		// Add the number of subframes of the first frame
		numberOfSubFrames += frames.at(firstFrameIndex).numberOfSubFrames;

		// Determine the start and end frames for the loop (for cAnimationFrames)
		int startFrame = looped ? frames.size() - 1 : 1;
		int endFrame = looped ? frames.size() + frames.size() + 2 : frames.size();
		// Increment keyframe index (first keyframe is already stored a s a previous one)
		keyframeIndex++;

		// Loop through the frames to build the morph cache
		for (int k = startFrame; k < endFrame; k++)
		{
			// Calculate the modulo of the current frame index
			int kMod = k % frames.size();
			// Get the parameter of the current frame
			cOneParameter onePar = frames.at(kMod).parameters.GetAsOneParameter(fullParameterName);
			// If the parameter is not empty, add data to the morph object
			if (!onePar.IsEmpty())
			{
				// add parameter from previous keyframe. This trick is needed for correct calculation of
				// number of subframes
				morph[morphTableItemIndex]->AddData(
					previousKeyframeIndex, numberOfSubFrames, previousOnePar);
				// Update the previous parameter and frame index
				previousOnePar = onePar;
				previousK = kMod;
				previousKeyframeIndex = keyframeIndex;
				// Reset the number of subframes
				numberOfSubFrames = 0;
			}
			// Add the number of subframes of the current frame
			numberOfSubFrames += frames.at(kMod).numberOfSubFrames;
			// Increment keyframe index
			keyframeIndex++;
		}

		// Handle the looped case
		if (looped)
		{
			// Calculate the frame index offset for the loop
			frameIndexOffsetForLoop = frames.at(frames.size() - 2).numberOfSubFrames
																+ frames.at(frames.size() - 1).numberOfSubFrames;

			// Add data for the last frame in the loop from frame #1
			morph[morphTableItemIndex]->AddData(frames.size() + 1, frames.at(1).numberOfSubFrames,
				frames.at(1).parameters.GetAsOneParameter(fullParameterName));
		}
		else
		{
			// Set the frame index offset for non-looped animation to 0
			frameIndexOffsetForLoop = 0;
			// Add data for the last frame
			morph[morphTableItemIndex]->AddData(frames.size() - 1, 1,
				frames.at(frames.size() - 1).parameters.GetAsOneParameter(fullParameterName));
		}
	}

	// Interpolate each parameter
	cOneParameter oneParameter =
		morph[morphTableItemIndex]->Interpolate(frameIndex + frameIndexOffsetForLoop);
	// Apply audio animation to the parameter
	oneParameter = ApplyAudioAnimation(frameIndex, oneParameter, parameterName, params);
	// Return the interpolated parameter
	return oneParameter;
}

cAnimationFrames::sAnimationFrame cKeyframes::GetInterpolatedFrame(int frameIndex,
	std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractal)
{
	Q_UNUSED(fractal);													 // Unused fractal parameter
	int keyframe = GetKeyframeIndex(frameIndex); // Get the keyframe index for the given frame index
	int subIndex = GetSubIndex(frameIndex);			 // Get the sub-index for the given frame index

	sAnimationFrame interpolated; // Create an object to store the interpolated frame

	// Loop over all parameters
	for (int i = 0; i < listOfParameters.size(); i++)
	{
		// Construct the full parameter name
		QString fullParameterName =
			listOfParameters[i].containerName + "_" + listOfParameters[i].parameterName;

		cOneParameter oneParameter = InterpolateSingleParameter(i, keyframe,
			listOfParameters[i].parameterName, fullParameterName, subIndex, frameIndex, params);
		// Add the interpolated parameter to the interpolated frame
		interpolated.parameters.AddParamFromOneParameter(fullParameterName, oneParameter);
	}

	if (params && params->IfExists("keyframe_optical_flow_camera")
			&& params->Get<bool>("keyframe_optical_flow_camera"))
	{
		InterpolateCamera(frameIndex, params, &interpolated);
	}
	return interpolated; // Return the interpolated frame
}

void cKeyframes::InterpolateCamera(int frameIndex,
	const std::shared_ptr<cParameterContainer> &params, sAnimationFrame *interpolated) const
{
	const QString cameraName = "main_camera";
	const QString targetName = "main_target";
	const QString topName = "main_camera_top";
	if (!interpolated->parameters.IfExists(cameraName)
			|| !interpolated->parameters.IfExists(targetName))
		return;
	const bool topIsAnimated = interpolated->parameters.IfExists(topName);

	// keyframes with a defined camera
	std::vector<sCameraKey> keys;
	std::vector<std::pair<double, CVector3>> tops; // times and values of the defined top vectors
	int numberOfFrames = 0;
	for (const sAnimationFrame &frame : frames)
	{
		const cOneParameter camera = frame.parameters.GetAsOneParameter(cameraName);
		const cOneParameter target = frame.parameters.GetAsOneParameter(targetName);
		if (!camera.IsEmpty() && !target.IsEmpty())
		{
			sCameraKey key;
			key.time = numberOfFrames;
			key.camera = camera.Get<CVector3>(parameterContainer::valueActual);
			key.target = target.Get<CVector3>(parameterContainer::valueActual);
			key.top = params->Get<CVector3>("camera_top");
			keys.push_back(key);
		}
		if (topIsAnimated)
		{
			const cOneParameter top = frame.parameters.GetAsOneParameter(topName);
			if (!top.IsEmpty())
				tops.emplace_back(numberOfFrames, top.Get<CVector3>(parameterContainer::valueActual));
		}
		numberOfFrames += frame.numberOfSubFrames;
	}
	const int count = int(keys.size());
	if (count < 2) return;

	// An empty top vector is taken from the defined ones before and after it. The value in "params"
	// can't be used, because it belongs to the previously rendered frame.
	for (sCameraKey &key : keys)
	{
		if (tops.empty()) break;
		const auto next = std::find_if(tops.begin(), tops.end(),
			[&](const std::pair<double, CVector3> &top) { return top.first > key.time; });
		std::pair<double, CVector3> before = next != tops.begin() ? *(next - 1) : tops.back();
		std::pair<double, CVector3> after = next != tops.end() ? *next : tops.front();
		if (next == tops.begin()) before.first -= numberOfFrames;
		if (next == tops.end()) after.first += numberOfFrames;
		if (!looped && next == tops.begin()) before = after;
		if (!looped && next == tops.end()) after = before;

		key.top = before.second;
		if (after.first > before.first)
		{
			const double factor = (key.time - before.first) / (after.first - before.first);
			const CVector3 top = before.second * (1.0 - factor) + after.second * factor;
			if (top.Length() > 1e-3 * before.second.Length()) key.top = top; // not for opposite vectors
		}
	}

	if (looped)
	{
		// repeat the keys, so every segment has neighbours
		const std::vector<sCameraKey> period = keys;
		keys.clear();
		for (int i = -2; i < count + 2; i++)
		{
			const int index = (i + 2 * count) % count;
			sCameraKey key = period[index];
			key.time += double((i - index) / count) * numberOfFrames;
			keys.push_back(key);
		}
	}

	size_t k = 0;
	while (k + 2 < keys.size() && keys[k + 1].time <= frameIndex)
		k++;

	// without a distance to the target the normal interpolation is used between these keyframes
	if (!HasOpticalFlowView(keys[k]) || !HasOpticalFlowView(keys[k + 1])) return;

	const sCameraKey result = InterpolateCameraOpticalFlow(k > 0 ? &keys[k - 1] : nullptr, keys[k],
		keys[k + 1], k + 2 < keys.size() ? &keys[k + 2] : nullptr, frameIndex);

	const auto setParameter = [&](const QString &name, const CVector3 &value)
	{
		cOneParameter parameter = interpolated->parameters.GetAsOneParameter(name);
		parameter.Set(value, parameterContainer::valueActual);
		interpolated->parameters.SetFromOneParameter(name,
			ApplyAudioAnimation(frameIndex, parameter, name.mid(QString("main_").length()), params));
	};
	setParameter(cameraName, result.camera);
	setParameter(targetName, result.target);
	if (topIsAnimated) setParameter(topName, result.top);
}

void cKeyframes::GetInterpolatedFrameAndConsolidate(int index,
	std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractal)
{
	if (index >= 0 && index < GetTotalNumberOfFrames())
	{
		sAnimationFrame frame = GetInterpolatedFrame(index, params, fractal);

		for (auto &listOfParameter : listOfParameters)
		{
			std::shared_ptr<cParameterContainer> container =
				ContainerSelector(listOfParameter.containerName, params, fractal);
			QString parameterName = listOfParameter.parameterName;
			cOneParameter oneParameter =
				frame.parameters.GetAsOneParameter(listOfParameter.containerName + "_" + parameterName);

			container->SetFromOneParameter(parameterName, oneParameter);
		}
	}
	else
	{
		qWarning() << "cAnimationFrames::GetInterpolatedFrameAndConsolidate(int index): wrong index"
							 << index;
	}
}

void cKeyframes::ChangeMorphType(int parameterIndex, parameterContainer::enumMorphType morphType)
{
	using namespace parameterContainer;
	enumMorphType oldMorphType = listOfParameters[parameterIndex].morphType;
	if (morphType != oldMorphType)
	{
		if (parameterIndex < morph.size()) morph[parameterIndex]->Clear();

		listOfParameters[parameterIndex].morphType = morphType;
		QString fullParameterName = listOfParameters[parameterIndex].containerName + "_"
																+ listOfParameters[parameterIndex].parameterName;

		for (auto &frame : frames)
		{
			cOneParameter parameter = frame.parameters.GetAsOneParameter(fullParameterName);
			parameter.SetMorphType(morphType);
			frame.parameters.SetFromOneParameter(fullParameterName, parameter);
		}
	}
}
void cKeyframes::AddAnimatedParameter(const QString &parameterName,
	const cOneParameter &defaultValue, std::shared_ptr<cParameterContainer> params)
{
	morph.clear();
	cAnimationFrames::AddAnimatedParameter(parameterName, defaultValue, params);
}

bool cKeyframes::AddAnimatedParameter(const QString &fullParameterName,
	std::shared_ptr<cParameterContainer> param, std::shared_ptr<cFractalContainer> fractal)
{
	morph.clear();
	return cAnimationFrames::AddAnimatedParameter(fullParameterName, param, fractal);
}

void cKeyframes::RemoveAnimatedParameter(const QString &fullParameterName)
{
	morph.clear();
	cAnimationFrames::RemoveAnimatedParameter(fullParameterName);
}

void cKeyframes::setAudioParameterPrefix()
{
	audioTracks.SetPrefix("animsound");
}

void cKeyframes::UpdateFramesIndexesTable()
{
	int globalFrameCounter = 0;
	keyframesIndexesTable.clear();
	framesIndexesTable.clear();

	if (frames.count() > 0)
	{
		for (int k = 0; k < frames.count(); k++)
		{
			int numberOfSubframes = frames.at(k).numberOfSubFrames;

			framesIndexesTable.push_back(globalFrameCounter);

			if (!looped && k == frames.count() - 1) // last keyframe
			{
				numberOfSubframes = 1;
			}

			for (int f = 0; f < numberOfSubframes; f++)
			{
				keyframesIndexesTable.push_back(k);
				globalFrameCounter++;
			}
		}
	}
}

int cKeyframes::GetTotalNumberOfFrames() const
{
	return int(keyframesIndexesTable.size());
}

int cKeyframes::GetFramesPerKeyframe(int keyframeIndex) const
{
	return frames.at(keyframeIndex).numberOfSubFrames;
}

int cKeyframes::GetKeyframeIndex(int frameIndex) const
{
	if (frameIndex < static_cast<int>(keyframesIndexesTable.size()))
	{
		return keyframesIndexesTable.at(frameIndex);
	}
	else
	{
		qCritical() << "GetKeyframeIndex(int frameIndex): wrong frame index: " << frameIndex;
		return 0;
	}
}

int cKeyframes::GetFrameIndexForKeyframe(int keyframeIndex) const
{
	if (keyframeIndex < static_cast<int>(keyframesIndexesTable.size()))
	{
		return framesIndexesTable.at(keyframeIndex);
	}
	else
	{
		qCritical() << "GetFrameIndexForKeyframe(int keyframeIndex): wrong keyframe index: "
								<< keyframeIndex;
		return 0;
	}
}

int cKeyframes::GetSubIndex(int frameIndex) const
{
	int keyFrameIndex = GetKeyframeIndex(frameIndex);
	int frameIndexForKeyframe = framesIndexesTable.at(keyFrameIndex);
	return frameIndex - frameIndexForKeyframe;
}
