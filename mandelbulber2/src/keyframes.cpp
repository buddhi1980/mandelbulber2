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

#include <QDebug>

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
		if (looped)
		{
			AddLoopedMorphData(morph[morphTableItemIndex], fullParameterName);
			// frame #0 of the animation is after two keyframes
			frameIndexOffsetForLoop = frames.at(frames.size() - 2).numberOfSubFrames
																+ frames.at(frames.size() - 1).numberOfSubFrames;
		}
		else
		{
			int numberOfSubFrames = frames.at(0).numberOfSubFrames;
			int previousKeyframeIndex = 0;
			cOneParameter previousOnePar = frames.at(0).parameters.GetAsOneParameter(fullParameterName);

			// Loop through the frames to build the morph cache
			for (int k = 1; k < frames.size(); k++)
			{
				cOneParameter onePar = frames.at(k).parameters.GetAsOneParameter(fullParameterName);
				// If the parameter is not empty, add data to the morph object
				if (!onePar.IsEmpty())
				{
					// add parameter from previous keyframe. This trick is needed for correct calculation of
					// number of subframes
					morph[morphTableItemIndex]->AddData(
						previousKeyframeIndex, numberOfSubFrames, previousOnePar);
					previousOnePar = onePar;
					previousKeyframeIndex = k;
					numberOfSubFrames = 0;
				}
				numberOfSubFrames += frames.at(k).numberOfSubFrames;
			}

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

// Keyframes with a defined value for one period of the loop, and two more before and after it,
// which are needed for the splines
void cKeyframes::AddLoopedMorphData(cMorph *morphData, const QString &fullParameterName) const
{
	const int count = frames.size();
	const auto frameAt = [&](int index) -> const sAnimationFrame &
	{ return frames.at((index % count + count) % count); };

	bool anyDefined = false;
	for (const sAnimationFrame &frame : frames)
	{
		if (!frame.parameters.GetAsOneParameter(fullParameterName).IsEmpty()) anyDefined = true;
	}
	const auto isDefined = [&](int index)
	{
		return !anyDefined || !frameAt(index).parameters.GetAsOneParameter(fullParameterName).IsEmpty();
	};

	int first = 1;
	int last = count;
	for (int i = 0; i < 3; i++)
	{
		do
			first--;
		while (!isDefined(first));
	}
	do
		last--;
	while (!isDefined(last));
	for (int i = 0; i < 2; i++)
	{
		do
			last++;
		while (!isDefined(last));
	}

	int framesBefore = 0;
	for (int index = first; index <= last;)
	{
		const int keyframe = index;
		int numberOfSubFrames = 0;
		do
		{
			numberOfSubFrames += frameAt(index).numberOfSubFrames;
			if (index < -2) framesBefore += frameAt(index).numberOfSubFrames;
			index++;
		} while (!isDefined(index));
		morphData->AddData(keyframe, numberOfSubFrames,
			frameAt(keyframe).parameters.GetAsOneParameter(fullParameterName));
	}
	// the table of frames starts two keyframes before the first one, the same for all parameters
	morphData->RemoveFirstFrames(framesBefore);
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
	return interpolated; // Return the interpolated frame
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

void cKeyframes::UpdateLoopAndFramesIndexes(
	const std::shared_ptr<const cParameterContainer> &params)
{
	const bool newLooped = params->Get<bool>("keyframe_animation_loop") && GetNumberOfFrames() >= 3;
	// interpolation is prepared separately for looped and not looped animations
	if (newLooped != looped) ClearMorphCache();
	looped = newLooped;
	UpdateFramesIndexesTable();
}

QString cKeyframes::CheckFrameRange(int firstToRender, int lastToRender) const
{
	const int numberOfFrames = GetTotalNumberOfFrames();
	const int end = EndOfRange(lastToRender, numberOfFrames);
	if (firstToRender < 0 || firstToRender >= end)
	{
		return QObject::tr(
			"There is no frame to render in the range from %1 to %2. The animation has %3 frames.")
			.arg(firstToRender)
			.arg(qMax(end - 1, 0))
			.arg(numberOfFrames);
	}
	return QString();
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

bool cKeyframes::MultiplyFramesPerKeyframe(double multiplier)
{
	const double highest = 99999.0; // limit of frames_per_keyframe
	bool changed = false;
	for (sAnimationFrame &frame : frames)
	{
		if (frame.numberOfSubFrames <= 0) continue; // skipped keyframe
		const int numberOfSubFrames =
			qRound(qBound(1.0, frame.numberOfSubFrames * multiplier, highest));
		if (numberOfSubFrames != frame.numberOfSubFrames) changed = true;
		frame.numberOfSubFrames = numberOfSubFrames;
	}
	if (changed)
	{
		qDeleteAll(morph);
		morph.clear();
	}
	return changed;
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
