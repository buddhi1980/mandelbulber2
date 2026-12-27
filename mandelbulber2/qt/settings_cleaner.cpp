/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2020-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * TODO: description
 */

#include "settings_cleaner.h"

#include <memory>

#include "ui_settings_cleaner.h"

#include "thumbnail_widget.h"

#include "src/cimage.hpp"
#include "src/fractal_container.hpp"
#include "src/initparameters.hpp"
#include "src/interface.hpp"
#include "src/parameters.hpp"
#include "src/progress_text.hpp"
#include "src/system_data.hpp"
#include "src/wait.hpp"

cSettingsCleaner::cSettingsCleaner(QWidget *parent) : QDialog(parent), ui(new Ui::cSettingsCleaner)
{
	ui->setupUi(this);

	actualParams.reset(new cParameterContainer());
	actualFractalParams.reset(new cFractalContainer());

	setModal(true);

	int baseSize = int(systemData.GetPreferredThumbnailSize());
	int sizeMultiply = 2.0;
	int previewWidth = sizeMultiply * baseSize * 4 / 3;
	int previewHeight = sizeMultiply * baseSize;

	ui->previewwidget_actual->SetSize(previewWidth, previewHeight, 1);
	ui->previewwidget_actual->DisableThumbnailCache();
	ui->previewwidget_actual->DisableTimer();
	ui->previewwidget_actual->DisableRenderOnPaint();
	ui->previewwidget_actual->UseForandomizer(true);
	ui->previewwidget_cleaned->SetSize(previewWidth, previewHeight, 1);
	ui->previewwidget_cleaned->DisableThumbnailCache();
	ui->previewwidget_cleaned->DisableTimer();
	ui->previewwidget_cleaned->DisableRenderOnPaint();
	ui->previewwidget_cleaned->UseForandomizer(true);

	connect(ui->pushButton_stop, &QPushButton::clicked, this, &cSettingsCleaner::slotPressedStop);
	connect(ui->pushButton_ok, &QPushButton::clicked, this, &cSettingsCleaner::slotPressedOK);
	connect(ui->pushButton_cancel, &QPushButton::clicked, this, &cSettingsCleaner::slotPressedCancel);
	connect(ui->listWidget, &QListWidget::itemDoubleClicked, this, &cSettingsCleaner::slotRemoveItem);
}

cSettingsCleaner::~cSettingsCleaner()
{
	delete ui;
}

/**
 * Exception list for the cleaner. Parameters for which the small test preview cannot reliably
 * judge the visibility of a change (quality settings, postprocessing, iteration counts) must be
 * kept as they are. Used for both the main container and the fractal/node containers.
 */
static bool isParameterExcluded(const QString &parameterName)
{
	if (parameterName == "image_width") return true;
	if (parameterName == "image_height") return true;
	if (parameterName == "N") return true;
	if (parameterName == "detail_level") return true;
	// quality settings: the small preview doesn't show their effect
	if (parameterName == "DE_factor") return true;
	if (parameterName == "DE_thresh") return true;
	if (parameterName == "constant_DE_threshold") return true;
	// raymarching step limits - part of the advanced quality settings group, they change the
	// full render (and render time) even when the small preview looks identical
	if (parameterName == "advanced_quality") return true;
	if (parameterName == "abs_max_marching_step") return true;
	if (parameterName == "abs_min_marching_step") return true;
	if (parameterName == "rel_max_marching_step") return true;
	if (parameterName == "rel_min_marching_step") return true;
	if (parameterName == "detail_size_max") return true;
	if (parameterName == "detail_size_min") return true;
	if (parameterName == "deltade_relative_delta") return true;
	if (parameterName == "max_raymarching_steps") return true;
	// denoiser settings: their effect is hidden in the noise of the small preview
	if (parameterName == "MC_denoiser_enable") return true;
	if (parameterName == "MC_denoiser_strength") return true;
	// postprocessing saturation: a small change stays below the preview comparison threshold
	if (parameterName == "saturation") return true;
	// DoF geometry: blur size and focus plane are not reliably judged on the small preview,
	// and toggling DoF itself must not be undone while its parameters are kept
	if (parameterName == "DOF_enabled") return true;
	if (parameterName == "DOF_radius") return true;
	if (parameterName == "DOF_focus") return true;
	// iteration count: reduces render time but changes full-render quality of deep areas;
	// exists also in fractal/node containers (per formula slot), so it is checked in both loops
	if (parameterName == "formula_maxiter") return true;
	// selects which background colours are used; its effect depends on the view direction
	if (parameterName == "background_3_colors_enable") return true;
	if (parameterName == "reflections_max") return true;
	if (parameterName == "DOF_samples") return true;
	if (parameterName == "DOF_min_samples") return true;
	if (parameterName == "DOF_max_noise") return true;
	if (parameterName == "DOF_monte_carlo") return true;
	if (parameterName == "image_proportion") return true;
	if (parameterName == "MC_soft_shadows_enable") return true;
	if (parameterName == "antialiasing_enabled") return true;
	if (parameterName == "antialiasing_size") return true;
	if (parameterName == "antialiasing_ocl_depth") return true;
	if (parameterName == "antialiasing_adaptive") return true;
	if (parameterName == "description") return true;
	if (parameterName.contains("animSound")) return true;
	if (parameterName == "camera_distance_to_target") return true;
	if (parameterName == "camera_rotation") return true;
	if (parameterName == "view_distance_max") return true;
	if (parameterName == "stereo_mode") return true;
	// the test render shows frame 0, where the animation of textures has no effect
	if (parameterName.contains("mat") && parameterName.contains("texture_animation_")) return true;
	if (parameterName == "formula_code") return true;
	if (parameterName.contains("flight_")) return true;
	if (parameterName.contains("keyframe_")) return true;
	if (parameterName.contains("voxel_")) return true;
	if (parameterName.contains("mat") && parameterName.contains("is_defined")) return true;
	if (parameterName.contains("mat") && parameterName.contains("name")) return true;
	if (parameterName.contains("mat") && parameterName.contains("rough_surface")) return true;
	if (parameterName.contains("mat") && parameterName.contains("use_colors_from_palette"))
		return true;
	if (parameterName.contains("light") && parameterName.contains("is_defined")) return true;
	if (parameterName.contains("node") && parameterName.contains("definition")) return true;
	return false;
}

void cSettingsCleaner::runCleaner()
{
	Wait(100);
	QApplication::processEvents();

	ui->progressBar->setFormat(tr("Initializing"));
	ui->progressBar->setValue(0.0);

	*actualParams = *gPar;
	*actualFractalParams = *gParFractal;

	// render reference image
	ui->previewwidget_actual->AssignParameters(actualParams, actualFractalParams);
	ui->previewwidget_actual->update();

	if (!ui->previewwidget_actual->IsRendered())
	{
		ui->previewwidget_actual->slotRender();
		while (!ui->previewwidget_actual->IsRendered())
		{
			QApplication::processEvents();
			Wait(10);
		}
	}

	// render the same settings to check noise level
	ui->previewwidget_cleaned->AssignParameters(actualParams, actualFractalParams);
	ui->previewwidget_cleaned->update();
	if (!ui->previewwidget_cleaned->IsRendered())
	{
		ui->previewwidget_cleaned->slotRender();
		while (!ui->previewwidget_cleaned->IsRendered())
		{
			QApplication::processEvents();
			Wait(10);
		}
	}
	std::shared_ptr<cImage> actualImage = ui->previewwidget_actual->GetImage();
	std::shared_ptr<cImage> cleanedImage = ui->previewwidget_cleaned->GetImage();
	double referenceNoise = cleanedImage->VisualCompare(actualImage, false);
	double referenceDistane =
		gMainInterface->GetDistanceForPoint(actualParams->Get<CVector3>("camera"));

	QApplication::processEvents();

	// two pictures can be very similar by chance, so take the highest noise of several comparisons
	for (int i = 0; i < 3 && !stopRequest; i++)
	{
		ui->previewwidget_cleaned->AssignParameters(actualParams, actualFractalParams);
		ui->previewwidget_cleaned->slotRender();
		while (!ui->previewwidget_cleaned->IsRendered())
		{
			QApplication::processEvents();
			Wait(10);
		}
		cleanedImage = ui->previewwidget_cleaned->GetImage();
		// a blank picture has no noise here, so it can't raise the limit
		referenceNoise = qMax(referenceNoise, cleanedImage->VisualCompare(actualImage, true));
	}

	// Creating list of all non default parameters

	QList<sDefaultedParameter> listOfAllModifiedParameters;

	QList<QString> listOfMainParameters = actualParams->GetListOfParameters();
	for (QString parameterName : listOfMainParameters)
	{
		if (!actualParams->isDefaultValue(parameterName)
				&& actualParams->GetParameterType(parameterName) == paramStandard
				&& !isParameterExcluded(parameterName))
		{
			sDefaultedParameter par;
			par.parameterName = parameterName;
			par.actualContainer = actualParams;
			par.originalContainer = gPar;
			listOfAllModifiedParameters.append(par);
		}
	}
	for (int i = 0; i < actualFractalParams->size(); i++)
	{
		QList<QString> listOfFractalParameters = actualFractalParams->at(i)->GetListOfParameters();
		for (QString parameterName : listOfFractalParameters)
		{
			if (!actualFractalParams->at(i)->isDefaultValue(parameterName)
					&& actualFractalParams->at(i)->GetParameterType(parameterName) == paramStandard
					&& !isParameterExcluded(parameterName))
			{
				sDefaultedParameter par;
				par.parameterName = parameterName;
				par.actualContainer = actualFractalParams->at(i);
				par.originalContainer = gParFractal->at(i);
				listOfAllModifiedParameters.append(par);
			}
		}
	}

	// checking all listed parameters if can be defaulted
	// Defaulting one parameter can make another one irrelevant (e.g. disabling a feature hides
	// its sub-parameters), so the parameters which were kept are checked again until a pass
	// doesn't default anything more.

	const int maxPasses = 4;
	QList<sDefaultedParameter> listOfParametersToCheck = listOfAllModifiedParameters;
	cProgressText progressText;

	for (int pass = 1; pass <= maxPasses && !listOfParametersToCheck.isEmpty(); pass++)
	{
		progressText.ResetTimer();
		int count = 0;
		QList<sDefaultedParameter> listOfKeptParameters;

		for (sDefaultedParameter par : listOfParametersToCheck)
		{
			if (stopRequest) break;

			std::shared_ptr<cParameterContainer> container = par.actualContainer;
			QString parameterName = par.parameterName;

			//	qDebug() << container->GetContainerName() << parameterName;

			cOneParameter settingBeforeClean = container->GetAsOneParameter(parameterName);

			cOneParameter settingCleaned = settingBeforeClean;
			settingCleaned.SetMultiVal(settingCleaned.GetMultiVal(valueDefault), valueActual);
			container->SetFromOneParameter(parameterName, settingCleaned);

			ui->label_parameterName->setText(
				tr("Trying parameter: %1:%2").arg(container->GetContainerName()).arg(parameterName));

			double distanceAfterCleaning = gMainInterface->GetDistanceForPoint(
				actualParams->Get<CVector3>("camera"), actualParams, actualFractalParams);
			bool changedDistance = false;
			if (distanceAfterCleaning < referenceDistane * 0.9
					|| distanceAfterCleaning > referenceDistane * 1.1)
			{
				changedDistance = true;
				// qDebug() << "changed distance" << referenceDistane << distanceAfterCleaning;
			}

			if (!changedDistance)
			{
				ui->previewwidget_cleaned->AssignParameters(actualParams, actualFractalParams);
				QApplication::processEvents();
				ui->previewwidget_cleaned->slotRender();
				QApplication::processEvents();
				while (!ui->previewwidget_cleaned->IsRendered())
				{
					QApplication::processEvents();
					Wait(10);
				}
			}

			cleanedImage = ui->previewwidget_cleaned->GetImage();
			double diff = cleanedImage->VisualCompare(actualImage, false);

			if (diff > 1.5 * referenceNoise || changedDistance)
			{
				container->SetFromOneParameter(parameterName, settingBeforeClean);
				listOfKeptParameters.append(par);
			}
			else
			{
				QString itemText = QString("%1_%2: %3 -> %4")
														 .arg(container->GetContainerName())
														 .arg(parameterName)
														 .arg(settingBeforeClean.Get<QString>(valueActual))
														 .arg(settingCleaned.Get<QString>(valueActual));
				ui->listWidget->addItem(itemText);
				listOfAllDefaultedParameters.append(par);
			}

			count++;
			double progress = double(count) / listOfParametersToCheck.size();
			QString progressBarText = tr("Pass %1: %2").arg(pass).arg(progressText.getText(progress));
			ui->progressBar->setFormat(progressBarText);
			ui->progressBar->setValue(progress * 1000);

			QApplication::processEvents();
		}

		if (stopRequest) break;

		bool nothingDefaulted = listOfKeptParameters.size() == listOfParametersToCheck.size();
		listOfParametersToCheck = listOfKeptParameters;
		if (nothingDefaulted) break;
	}

	// render last version of image
	ui->previewwidget_cleaned->AssignParameters(actualParams, actualFractalParams);
	ui->previewwidget_cleaned->update();
	if (!ui->previewwidget_cleaned->IsRendered())
	{
		ui->previewwidget_cleaned->slotRender();
		while (!ui->previewwidget_cleaned->IsRendered())
		{
			QApplication::processEvents();
			Wait(10);
		}
	}

	ui->pushButton_stop->setDisabled(true);
}

void cSettingsCleaner::closeEvent(QCloseEvent *event)
{
	event->accept();
	stopRequest = true;
}

void cSettingsCleaner::slotPressedStop()
{
	stopRequest = true;
}

void cSettingsCleaner::slotPressedOK()
{
	*gPar = *actualParams;
	*gParFractal = *actualFractalParams;
	close();
}
void cSettingsCleaner::slotPressedCancel()
{
	close();
}

void cSettingsCleaner::slotRemoveItem(QListWidgetItem *item)
{
	int row = ui->listWidget->row(item);
	delete item;

	sDefaultedParameter defaultedParameter = listOfAllDefaultedParameters.at(row);

	defaultedParameter.actualContainer->SetFromOneParameter(defaultedParameter.parameterName,
		defaultedParameter.originalContainer->GetAsOneParameter(defaultedParameter.parameterName));

	listOfAllDefaultedParameters.removeAt(row);

	ui->previewwidget_cleaned->AssignParameters(actualParams, actualFractalParams);
	ui->previewwidget_cleaned->update();
	if (!ui->previewwidget_cleaned->IsRendered())
	{
		ui->previewwidget_cleaned->slotRender();
		while (!ui->previewwidget_cleaned->IsRendered())
		{
			QApplication::processEvents();
			Wait(10);
		}
	}
}
