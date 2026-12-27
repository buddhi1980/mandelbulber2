/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-17 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Animated parameters which are left from a formula that was replaced by another one
 */

#ifndef MANDELBULBER2_SRC_UNUSED_ANIMATION_PARAMETERS_H_
#define MANDELBULBER2_SRC_UNUSED_ANIMATION_PARAMETERS_H_

#include <memory>

#include <QStringList>

class cAnimationFrames;
class cFractalContainer;
class cParameterContainer;
class QWidget;

// Finds the parameters of a formula slot which are in the panel (.ui file) or in the code (OpenCL
// file) of a formula. Returns false when one of the files is missing, damaged or has no parameters.
bool FindUsedParameters(const QString &uiFilename, const QString &codeFilename,
	std::shared_ptr<const cParameterContainer> slotParams, QStringList &names);

// Full names (container_parameter) of the animated parameters of formula slots which don't belong
// to the formula that is selected in the slot. Slots with a custom formula are left out, because it
// can use every parameter. Parameters which every slot has (weight, iterations...), parameters with
// a script and parameters used by scripts are left out too.
QStringList FindUnusedFormulaParameters(const cAnimationFrames &frames,
	std::shared_ptr<const cParameterContainer> params,
	std::shared_ptr<const cFractalContainer> fractalParams);

// Asks the user whether to remove them from the animation. Returns the names of the parameters to
// remove, or an empty list.
QStringList AskToRemoveUnusedFormulaParameters(const cAnimationFrames &frames,
	std::shared_ptr<const cParameterContainer> params,
	std::shared_ptr<const cFractalContainer> fractalParams, QWidget *parent);

#endif /* MANDELBULBER2_SRC_UNUSED_ANIMATION_PARAMETERS_H_ */
