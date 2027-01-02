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

#ifndef MANDELBULBER2_SRC_KEYFRAMES_HPP_
#define MANDELBULBER2_SRC_KEYFRAMES_HPP_

#include <memory>
#include <vector>

#include <QObject>

#include "animation_frames.hpp"
#include "morph.hpp"

class cKeyframes : public cAnimationFrames
{
	// definitions:
	// frame means animation keyframe
	// interpolatedFrame means animation frame

public:
	cKeyframes();
	~cKeyframes() override;
	cKeyframes(const cKeyframes &source);
	cKeyframes &operator=(const cKeyframes &source);
	sAnimationFrame GetInterpolatedFrame(int frameIndex, std::shared_ptr<cParameterContainer> params,
		std::shared_ptr<cFractalContainer> fractal);
	void GetInterpolatedFrameAndConsolidate(int index, std::shared_ptr<cParameterContainer> params,
		std::shared_ptr<cFractalContainer> fractal);
	int GetFramesPerKeyframe(int keyframeIndex) const;
	// Makes all keyframes longer or shorter by the same factor. Returns true if any number of frames
	// has changed. A keyframe with frames keeps at least one, so it doesn't get lost.
	bool MultiplyFramesPerKeyframe(double multiplier);
	void ChangeMorphType(int parameterIndex, parameterContainer::enumMorphType morphType);
	void ClearMorphCache() { morph.clear(); }
	void AddAnimatedParameter(const QString &parameterName, const cOneParameter &defaultValue,
		std::shared_ptr<cParameterContainer> params = nullptr) override;
	bool AddAnimatedParameter(const QString &fullParameterName,
		std::shared_ptr<cParameterContainer> param,
		std::shared_ptr<cFractalContainer> fractal) override;
	void RemoveAnimatedParameter(const QString &fullParameterName) override;
	void setAudioParameterPrefix() override;
	void UpdateFramesIndexesTable();
	// sets the loop from the settings (it needs at least 3 keyframes) and updates the table of frames
	void UpdateLoopAndFramesIndexes(const std::shared_ptr<const cParameterContainer> &params);
	int GetTotalNumberOfFrames() const;
	// Returns a message for the user when no frame can be rendered, otherwise an empty text. Takes
	// the values of keyframe_first_to_render and keyframe_last_to_render: indexes of the first and of
	// the last rendered frame, last 0 means all frames.
	QString CheckFrameRange(int firstToRender, int lastToRender) const;
	int GetKeyframeIndex(int frameIndex) const;
	std::vector<int> GetKeyframesIndexesTable() const { return keyframesIndexesTable; }
	int GetFrameIndexForKeyframe(int keyframeIndex) const;
	int GetSubIndex(int frameIndex) const;
	const std::vector<int> &getFramesIndexesTable() const { return framesIndexesTable; }
	void SetLooped(bool _looped) { this->looped = _looped; }
	cOneParameter InterpolateSingleParameter(int i, int keyframe, const QString &parameterName,
		const QString &fullParameterName, int subIndex, int frameIndex,
		const std::shared_ptr<cParameterContainer> &params);

private:
	QList<cMorph *> morph;
	std::vector<int> keyframesIndexesTable;
	std::vector<int> framesIndexesTable;
	bool looped = false;
	int frameIndexOffsetForLoop = 0;

	void AddLoopedMorphData(cMorph *morphData, const QString &fullParameterName) const;
};

extern std::shared_ptr<cKeyframes> gKeyframes;

#endif /* MANDELBULBER2_SRC_KEYFRAMES_HPP_ */
