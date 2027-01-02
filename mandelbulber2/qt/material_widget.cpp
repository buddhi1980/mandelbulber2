/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cMaterialWidget - promoted cThumbnailWidget for displaying a material in a widget
 *
 * This class periodically checks for changes in assigned material and rerenders
 * the material on a "default" mandelbulb fractal.
 * See also other functionality inherited from cThumbnailWidget.
 */

#include "material_widget.h"

#include <QMouseEvent>

#include "formula/definition/all_fractal_list_enums.hpp"
#include "src/fractal_container.hpp"
#include "src/fractal_enums.h"
#include "src/fractparams.hpp"
#include "src/global_data.hpp"
#include "src/initparameters.hpp"
#include "src/material.h"
#include "src/object_node_type.h"
#include "src/settings.hpp"
#include "src/synchronize_interface.hpp"
#include "src/system_data.hpp"
#include "src/system_directories.hpp"

cMaterialWidget::cMaterialWidget(QWidget *parent)
		: cThumbnailWidget(
				systemData.GetPreferredThumbnailSize(), systemData.GetPreferredThumbnailSize(), 2, parent)
{
	Init();
}

cMaterialWidget::cMaterialWidget(int _width, int _height, int _oversample, QWidget *parent)
		: cThumbnailWidget(_width, _height, _oversample, parent)
{
	Init();
}

void cMaterialWidget::Init()
{
	paramsHandle = nullptr;
	// DisableThumbnailCache();
	DisableTimer();

	previewWidth = width();
	previewHeight = height();

	timerPeriodicRefresh = new QTimer(this);
	timerPeriodicRefresh->setSingleShot(true);
	connect(timerPeriodicRefresh, SIGNAL(timeout()), this, SLOT(slotPeriodicRender()));

	timerPeriodicUpdateData = new QTimer(this);
	timerPeriodicUpdateData->setSingleShot(true);
	connect(timerPeriodicUpdateData, SIGNAL(timeout()), this, SLOT(slotPeriodicUpdateData()));
	timerPeriodicUpdateData->start(100);

	connect(this, SIGNAL(settingsChanged()), this, SLOT(slotMaterialChanged()));
	actualMaterialIndex = 0;
	setMinimumSize(previewWidth, previewHeight);
	initialized = false;
	dataAssigned = false;
	timeUpdateData = 0;
	timeAssignData = 0;
}

cMaterialWidget::~cMaterialWidget()
{
	// see destructor in parent cThumbnailWidget
}

void cMaterialWidget::AssignMaterial(
	std::shared_ptr<cParameterContainer> _params, int materialIndex, QWidget *_materialEditorWidget)
{
	paramsHandle = _params;
	paramsCopy = *_params;
	actualMaterialIndex = materialIndex;
	materialEditorWidget = _materialEditorWidget;
	dataAssigned = true;
	initialized = false;
}

void cMaterialWidget::InitializeData()
{
	if (dataAssigned && !initialized)
	{
		QElapsedTimer timerAssignData;
		timerAssignData.start();

		std::shared_ptr<cParameterContainer> newParams(new cParameterContainer());
		std::shared_ptr<cFractalContainer> newFractal(new cFractalContainer());
		newFractal->resize(1);

		newParams->SetContainerName("material");
		InitParams(newParams);
		InitNodeParams(1, newParams);

		for (int i = 0; i < newFractal->size(); i++)
		{
			newFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
			InitFractalParams(newFractal->at(i));
		}
		InitMaterialParams(1, newParams);
		InitLightParams(1, newParams);
		newParams->Set("objects_tree_enable", true);
		newParams->Set("node_0001_definition",
			QString("fractal preview,1,%1,0,1,0").arg(int(enumNodeType::fractal)));
		newParams->Set("node_0001_material", 1);
		newFractal->at(0)->Set("formula", int(fractal::mandelbulb));

		if (paramsCopy.IfExists(cMaterial::Name("is_defined", actualMaterialIndex)))
		{

			// copy parameters from main parameter container to temporary container for material
			for (int i = 0; i < cMaterial::paramsList.size(); i++)
			{
				cOneParameter parameter = paramsCopy.GetAsOneParameter(
					cMaterial::Name(cMaterial::paramsList.at(i), actualMaterialIndex));
				newParams->SetFromOneParameter(cMaterial::Name(cMaterial::paramsList.at(i), 1), parameter);
			}

			newParams->Set("camera", CVector3(1.5, -2.5, 0.7));
			newParams->Set("raytraced_reflections", true);
			newParams->Set("N", 3);
			newParams->Set("DE_thresh", 0.1);
			newParams->Set("constant_DE_threshold", true);
			newParams->Set("node_0001_enabled", true);
			newParams->Set("node_0001_formula_maxiter", 3);
			newFractal->at(0)->Set("power", 5);
			newFractal->at(0)->Set("formula_maxiter", 3);
			newParams->Set("textured_background", true);
			newParams->Set("file_background",
				QDir::toNativeSeparators(
					systemDirectories.sharedDir + "textures" + QDir::separator() + "grid.png"));
			newParams->Set("mat1_texture_scale", CVector3(1.0, 1.0, 1.0));
			newParams->Set("mat1_displacement_texture_height", 0.01);
			// Since 2.36 a light contributes to the render only when a "light" node
			// exists in the objects tree. Setting light1_is_defined alone produced an
			// unlit (black) preview object, so use the canonical recipe which creates
			// both the light1_* parameters and their tree node (node_0002 here).
			InitDefaultSceneLight(newParams);
		}
		else
		{
			newParams->Set("camera", CVector3(1.5, -2.5, 0.7));
			newParams->Set("node_0001_enabled", false);
			newParams->Set("textured_background", true);
			newParams->Set("file_background",
				QDir::toNativeSeparators(systemDirectories.sharedDir + "textures" + QDir::separator()
																 + "material is not defined.png"));
			newParams->Set("textured_background_map_type", int(params::mapFlat));
		}

		// call parent assignation
		// maybe disable preview saving, to not pollute hard drive?
		AssignParameters(newParams, newFractal);
		update();
		timeAssignData = timerAssignData.nsecsElapsed() / 1e9;

		if (materialEditorWidget)
		{
			int time = int((timeUpdateData + timeAssignData + lastRenderTime) * 2000.0 + 1);
			// qDebug() << timeAssignData << timeUpdateData << lastRenderTime << time;
			timerPeriodicRefresh->start(time);
		}
		initialized = true;
	}
}

void cMaterialWidget::slotPeriodicRender()
{
	if (!visibleRegion().isEmpty())
	{
		QElapsedTimer elapsedTimer;
		elapsedTimer.start();
		if (paramsHandle && materialEditorWidget)
		{
			SynchronizeInterfaceWindow(materialEditorWidget, paramsHandle, qInterface::read);
			AssignMaterial(paramsHandle, actualMaterialIndex, materialEditorWidget);
		}
		update();
		timeUpdateData = elapsedTimer.nsecsElapsed() / 1e9;
	}
	if (!timerPeriodicRefresh->isActive())
	{
		int time = int((timeUpdateData + timeAssignData + lastRenderTime) * 2000.0 + 1);
		if (time > 10000) time = 10000;

		timerPeriodicRefresh->start(time);
	}
}

void cMaterialWidget::slotPeriodicUpdateData()
{
	if (!visibleRegion().isEmpty())
	{
		InitializeData();
	}
	timerPeriodicUpdateData->start(500);
}

QSize cMaterialWidget::sizeHint() const
{
	return QSize(previewWidth, previewHeight);
}

void cMaterialWidget::AssignMaterial(const QString &text, int materialIndex)
{
	cSettings settings(cSettings::formatCondensedText);
	settings.LoadFromString(text);
	std::shared_ptr<cParameterContainer> newParams(new cParameterContainer);
	InitMaterialParams(materialIndex, newParams);
	settings.Decode(newParams, nullptr);
	AssignMaterial(newParams, materialIndex);
}

void cMaterialWidget::slotMaterialChanged()
{
	emit materialChanged(actualMaterialIndex);
}

void cMaterialWidget::mousePressEvent(QMouseEvent *event)
{
	emit clicked(event->button());
	QWidget::mousePressEvent(event);
}
