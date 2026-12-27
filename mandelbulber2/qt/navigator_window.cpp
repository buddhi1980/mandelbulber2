/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2024 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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

#include "navigator_window.h"

#include <QThread>

#include "ui_navigator_window.h"

#include "dock_effects.h"
#include "dock_fractal.h"
#include "fractal_object.h"
#include "src/ao_modes.h"
#include "src/cimage.hpp"
#include "src/common_math.h"
#include "src/error_message.hpp"
#include "src/fractal_container.hpp"
#include "src/global_data.hpp"
#include "src/system_data.hpp"
#include "src/image_scale.hpp"
#include "src/initparameters.hpp"
#include "src/interface.hpp"
#include "src/light.h"
#include "src/lights.hpp"
#include "src/manipulations.h"
#include "src/parameters.hpp"
#include "src/render_job.hpp"
#include "src/render_window.hpp"
#include "src/rendering_configuration.hpp"
#include "src/settings.hpp"
#include "src/shortcuts.h"
#include "src/synchronize_interface.hpp"
#include "src/wait.hpp"
#include "src/write_log.hpp"

cNavigatorWindow::cNavigatorWindow(QWidget *parent) : QDialog(parent), ui(new Ui::cNavigatorWindow)
{
	ui->setupUi(this);
	ui->widgetNavigationButtons->HideSomeButtons();
	setModal(false);
	setWindowTitle(tr("Navigator"));

	manipulations = new cManipulations(this);

	connect(ui->widgetNavigationButtons, &cDockNavigation::signalRender, this,
		&cNavigatorWindow::StartRender);
	connect(
		ui->widgetNavigationButtons, &cDockNavigation::signalStop, this, &cNavigatorWindow::StopRender);
	connect(manipulations, &cManipulations::signalRender, this, &cNavigatorWindow::StartRender);
	connect(manipulations, &cManipulations::signalStop, this, &cNavigatorWindow::StopRender);

	connect(ui->widgetNavigationButtons, &cDockNavigation::signalCameraMovementModeChanged, this,
		&cNavigatorWindow::slotCameraMovementModeChanged);

	connect(ui->widgetRenderedImage, &RenderedImage::singleClick, this,
		&cNavigatorWindow::slotMouseClickOnImage);
	connect(ui->widgetRenderedImage, &RenderedImage::mouseWheelRotatedWithKey, this,
		&cNavigatorWindow::slotMouseWheelRotatedWithKeyOnImage);

	connect(ui->widgetRenderedImage, &RenderedImage::mouseDragStart, this,
		&cNavigatorWindow::slotMouseDragStart);
	connect(ui->widgetRenderedImage, &RenderedImage::mouseDragFinish, this,
		&cNavigatorWindow::slotMouseDragFinish);
	connect(ui->widgetRenderedImage, &RenderedImage::mouseDragDelta, this,
		&cNavigatorWindow::slotMouseDragDelta);

	connect(
		ui->pushButtonUse, &QPushButton::pressed, this, &cNavigatorWindow::slotButtonUseParameters);
	connect(ui->pushButtonUse_without_camera, &QPushButton::pressed, this,
		&cNavigatorWindow::slotButtonUseParametersWithoutCamera);
	connect(ui->pushButtonCancel, &QPushButton::pressed, this, &cNavigatorWindow::slotButtonCancel);

	connect(manipulations, &cManipulations::signalDisablePeriodicRefresh, this,
		&cNavigatorWindow::slotDisablePeriodicRefresh);
	connect(manipulations, &cManipulations::signalReEnablePeriodicRefresh, this,
		&cNavigatorWindow::slotReEnablePeriodicRefresh);
	connect(manipulations, &cManipulations::signalRefreshPostEffects, this,
		&cNavigatorWindow::slotRefreshMainImage);

	connect(ui->toolButton_multiMode, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOtpionMulti);
	connect(ui->toolButton_rotMode, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOtpionRotate);
	connect(ui->toolButton_rotAroundMode, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOtpionRotateAround);
	connect(ui->toolButton_rollMode, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOtpionRoll);
	connect(ui->toolButton_moveMode, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOtpionMove);
	connect(ui->toolButton_preciseRotation, &QToolButton::toggled, manipulations,
		&cManipulations::slotToggledOPtionPreciseRotation);

	connect(ui->comboBox_mouse_click_function, SIGNAL(currentIndexChanged(int)), this,
		SLOT(slotChangedComboMouseClickFunction(int)));

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
	// checkStateChanged(Qt::CheckState) replaces the deprecated stateChanged(int) since Qt 6.7
	connect(ui->checkBox_navigator_dark_glow, &QCheckBox::checkStateChanged, this,
		&cNavigatorWindow::slotDarkGlowEnabled);
#else
	connect(ui->checkBox_navigator_dark_glow, &QCheckBox::stateChanged, this,
		&cNavigatorWindow::slotDarkGlowEnabled);
#endif

	connect(ui->widgetRenderedImage, &RenderedImage::keyPress, this,
		&cNavigatorWindow::slotKeyPressOnImage);
	connect(ui->widgetRenderedImage, &RenderedImage::keyRelease, this,
		&cNavigatorWindow::slotKeyReleaseOnImage);

	gMainInterface->StopRender();

	buttonPressTimer = new QTimer(this);
	connect(buttonPressTimer, &QTimer::timeout, this, &cNavigatorWindow::slotButtonLongPress);
	buttonPressTimer->start(100);

	cInterface::ColorizeGroupBoxes(
		ui->widgetNavigationButtons, gPar->Get<int>("ui_colorize_random_seed"));

	cInterface::AdjustLayoutSpacing(this, gPar->Get<int>("ui_layout_spacing"));

	restoreGeometry(gMainInterface->settings.value("navigatorWindowGeometry").toByteArray());

	SynchronizeInterfaceWindow(ui->groupBox_navigator_options, gPar, qInterface::write);
}

void cNavigatorWindow::AddLeftWidget(QWidget *widget)
{
	leftWidget = widget;
	ui->scrollAreaParameterSetContents->layout()->addWidget(widget);

	if (leftWidget)
	{
		QList<QWidget *> childWidgets =
			leftWidget->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);

		for (auto child : childWidgets)
		{
			cInterface::ColorizeGroupBoxes(child, gPar->Get<int>("ui_colorize_random_seed"));
			cInterface::AdjustLayoutSpacing(child, gPar->Get<int>("ui_layout_spacing"));
		}

		cDockEffects *dockEffects = dynamic_cast<cDockEffects *>(leftWidget);
		if (dockEffects)
		{
			connect(manipulations, &cManipulations::signalWriteInterfaceBasicFog, dockEffects,
				&cDockEffects::slotSynchronizeInterfaceBasicFog);
			connect(manipulations, &cManipulations::signalWriteInterfaceDOF, dockEffects,
				&cDockEffects::slotSynchronizeInterfaceDOF);
			connect(manipulations, &cManipulations::signalWriteInterfaceRandomLights, dockEffects,
				&cDockEffects::slotSynchronizeInterfaceRandomLights);
			connect(dockEffects, &cDockEffects::signalRefreshPostEffects, this,
				&cNavigatorWindow::slotRefreshMainImage);
			connect(manipulations, &cManipulations::signalWriteInterfaceLights, dockEffects,
				&cDockEffects::slotSynchronizeInterfaceLights);
		}
	}
}

cNavigatorWindow::~cNavigatorWindow()
{
	delete ui;
}

void cNavigatorWindow::SetInitialParameters(
	std::shared_ptr<cParameterContainer> _params, std::shared_ptr<cFractalContainer> _fractalParams)
{
	if (!leftWidget)
	{
		ui->groupBoxParameterSet->hide();
	}

	params.reset(new cParameterContainer());
	fractalParams.reset(new cFractalContainer());

	sourceParams = _params;
	sourceFractalParams = _fractalParams;

	*params = *_params;
	if (_fractalParams) *fractalParams = *_fractalParams;

	QRect availableScreenGeometry = QGuiApplication::screens().first()->availableGeometry();
	int maxWindowWidth = availableScreenGeometry.width();
	int maxWindowHeight = availableScreenGeometry.height();

	imageProportion = double(params->Get<int>("image_width")) / params->Get<int>("image_height");

	initImageWidth = maxWindowWidth / (4 - ui->comboBox_navigator_preview_size->currentIndex());
	initImageHeight = maxWindowHeight / (3.2 - ui->comboBox_navigator_preview_size->currentIndex());

	if (!leftWidget) initImageWidth = initImageWidth * 120 / 100;

	if (initImageWidth / imageProportion < initImageHeight)
	{
		initImageHeight = initImageWidth / imageProportion;
	}
	else
	{
		initImageWidth = initImageHeight * imageProportion;
	}

	image.reset(new cImage(initImageWidth, initImageHeight, false));
	ui->widgetRenderedImage->AssignImage(image);
	image->SetResizeOnChangeSize(true);
	image->SetFastPreview(true);
	image->CreatePreview(1.0, initImageWidth, initImageHeight, ui->widgetRenderedImage);
	image->UpdatePreview();

	ui->widgetRenderedImage->AssignParameters(params, fractalParams);
	ui->widgetNavigationButtons->AssignParameterContainers(params, fractalParams);

	cMyWidgetWithParams *widgetWithParams = dynamic_cast<cMyWidgetWithParams *>(leftWidget);

	if (widgetWithParams)
	{
		widgetWithParams->AssignSpecialWidgets(
			ui->widgetRenderedImage, ui->comboBox_mouse_click_function);
		widgetWithParams->AssignParameterContainers(params, fractalParams);
	}

	manipulations->AssignParameterContainers(params, fractalParams);
	manipulations->AssingImage(image);

	cDockEffects *widgetDockEfects = nullptr;
	cDockFractal *widgetDockFractal = nullptr;
	if (leftWidget)
	{
		widgetDockEfects = qobject_cast<cDockEffects *>(leftWidget);
		widgetDockFractal = qobject_cast<cDockFractal *>(leftWidget);
	}

	manipulations->AssignWidgets(
		ui->widgetRenderedImage, ui->widgetNavigationButtons, widgetDockEfects, widgetDockFractal);

	cInterface::ComboMouseClickUpdate(ui->comboBox_mouse_click_function, params);

	connect(ui->comboBox_navigator_preview_size, SIGNAL(currentIndexChanged(int)), this,
		SLOT(slotChangedPreviewSize()));

	// StartRender();
}

void cNavigatorWindow::SynchronizeInterface(qInterface::enumReadWrite mode)
{
	SynchronizeInterfaceWindow(ui->frameNavigationButtons, params, mode);

	if (leftWidget)
	{
		if (cFractalObject *fractalWidget = qobject_cast<cFractalObject *>(leftWidget))
		{
			int tabIndex = fractalWidget->GetTabIndex();
			fractalWidget->SynchronizeFractal(fractalParams->at(tabIndex), mode);
			fractalWidget->SynchronizeInterface(params, mode);
		}
		else if (cDockFractal *dockFractalWidget = qobject_cast<cDockFractal *>(leftWidget))
		{
			dockFractalWidget->SynchronizeInterfaceFractals(params, fractalParams, mode);
		}
		else
		{
			SynchronizeInterfaceWindow(ui->groupBoxParameterSet, params, mode);
		}
	}

	SynchronizeInterfaceWindow(ui->groupBox_navigator_options, gPar, qInterface::read);
}

void cNavigatorWindow::AllPrepared()
{
	InitPeriodicRefresh();
}

void cNavigatorWindow::StartRender()
{
	manipulations->IncreaseNumberOfStartedRenders();
	if (!image->IsUsed())
	{
		image->BlockImage();
		WriteLog("cInterface::StartRender(void) - image was free", 2);
	}
	else
	{
		WriteLog("cInterface::StartRender(void) - image was used by another instance", 2);
		stopRequest = true;
		while (image->IsUsed())
		{
			Wait(10);
			stopRequest = true;
		}
		image->BlockImage();
	}

	SynchronizeInterface(qInterface::read);

	// check if something was changed in settings
	cSettings tempSettings(cSettings::formatCondensedText);
	tempSettings.CreateText(params, fractalParams);
	autoRefreshLastHash = tempSettings.GetHashCode();

	std::shared_ptr<cParameterContainer> tempParams(new cParameterContainer());
	std::shared_ptr<cFractalContainer> tempFractalParams(new cFractalContainer());
	*tempParams = *params;
	*tempFractalParams = *fractalParams;

	tempParams->Set("image_preview_scale", 0.0);

	int width = 0;
	int height = 0;
	int intSizeFactor = 0;

	QRect availableScreenGeometry = QGuiApplication::screens().first()->availableGeometry();
	int maxWindowWidth = availableScreenGeometry.width();
	int maxWindowHeight = availableScreenGeometry.height();

	int newInitImageWidth =
		1.2 * maxWindowWidth / (4.0 - ui->comboBox_navigator_preview_size->currentIndex());
	int newInitImageHeight =
		maxWindowHeight / (3.2 - ui->comboBox_navigator_preview_size->currentIndex());

	if (!leftWidget) newInitImageWidth = newInitImageWidth * 120 / 100;

	if (newInitImageWidth / imageProportion < newInitImageHeight)
	{
		newInitImageHeight = newInitImageWidth / imageProportion;
	}
	else
	{
		newInitImageWidth = initImageHeight * imageProportion;
	}

	if ((newInitImageHeight != initImageHeight) || newInitImageWidth != initImageWidth)
	{
		initImageHeight = newInitImageHeight;
		initImageWidth = newInitImageWidth;
		ui->widgetRenderedImage->setFixedWidth(initImageWidth);
		ui->widgetRenderedImage->setFixedHeight(initImageHeight);
		image->ChangeSize(initImageWidth, initImageHeight, sImageOptional());
		image->CreatePreview(1.0, initImageWidth, initImageHeight, ui->widgetRenderedImage);
	}

	if (forcedSizeFactor > 0)
	{
		intSizeFactor = forcedSizeFactor;
		forcedSizeFactor = 0;
	}
	else
	{
		if (ui->comboBox_navigator_preview_quality->currentIndex() == 0)
		{
			double sizeFactor = 8 * (lastRenderedTimeOfSmallPart + 0.001) * lastSizefactor;

			intSizeFactor = lastSizefactor;
			if (sizeFactor > (lastSizefactor - 1) * 2.0 || sizeFactor < (lastSizefactor - 1) * 0.5)
			{
				intSizeFactor = int(sizeFactor) + 1;
			}
			intSizeFactor = clamp(intSizeFactor, 1, 16);

			lastSizefactor = lastSizefactor + (intSizeFactor - lastSizefactor) * 0.3;
			intSizeFactor = lastSizefactor;
		}
		else
		{
			lastSizefactor = intSizeFactor =
				pow(2, ui->comboBox_navigator_preview_quality->currentIndex() - 1);
		}
	}

	if (params->Get<int>("opencl_mode") == 0
			&& ui->comboBox_navigator_preview_quality->currentIndex() == 0)
		lastSizefactor = intSizeFactor = 1;

	width = clamp(int(initImageWidth / intSizeFactor), 64, initImageWidth);
	height = width / imageProportion;

	tempParams->Set("image_width", width);
	tempParams->Set("image_height", height);
	tempParams->Set("detail_level", params->Get<double>("detail_level") * intSizeFactor);

	lastIntSizeFactor = intSizeFactor;

	if (params::enumAOMode(params->Get<int>("ambient_occlusion_mode")) == params::AOModeScreenSpace
			|| ui->checkBox_navigator_dark_glow->isChecked())
	{
		tempParams->Set("ambient_occlusion_mode", int(params::AOModeFast));
		tempParams->Set("ambient_occlusion_fast_tune", 0.5);
	}

	if (!ui->checkBox_navigator_shadows->isChecked())
	{
		QList<int> listOfLights = cLights::GetListOfLights(tempParams);
		for (int lightIndex : listOfLights)
		{
			tempParams->Set(cLight::Name("cast_shadows", lightIndex), false);
		}
	}

	if (!ui->checkBox_navigator_reflections->isChecked())
		tempParams->Set("raytraced_reflections", false);

	if (!ui->checkBox_navigator_volumetrics->isChecked())
	{
		tempParams->Set("volumetric_fog_enabled", false);
		tempParams->Set("iteration_fog_enable", false);
		tempParams->Set("clouds_enable", false);
		tempParams->Set("glow_enabled", false);
		tempParams->Set("basic_fog_enabled", false);
	}

	if (!ui->checkBox_navigator_monte_carlo->isChecked())
	{
		tempParams->Set("DOF_monte_carlo", false);
	}

	if (ui->checkBox_navigator_dark_glow->isChecked())
	{
		tempParams->Set("glow_enabled", true);
		tempParams->Set("glow_intensity", 4.0);
		tempParams->Set("glow_color_1", sRGB(0, 0, 0));
		tempParams->Set("glow_color_2", sRGB(0, 0, 0));
		tempParams->Set("ambient_occlusion_fast_tune", 1.0);
	}

	tempParams->Set("antialiasing_enabled", false);

	cRenderJob *renderJob = new cRenderJob(tempParams, tempFractalParams, image, 1, &stopRequest,
		ui->widgetRenderedImage); // deleted by deleteLater()
	renderJob->settingsFile = QFileInfo(systemData.lastSettingsFile).fileName();

	connect(renderJob, SIGNAL(updateImage()), ui->widgetRenderedImage, SLOT(update()));
	connect(renderJob, &cRenderJob::sendRenderedTilesList, ui->widgetRenderedImage,
		&RenderedImage::showRenderedTilesList);
	connect(renderJob, &cRenderJob::signalSmallPartRendered, manipulations,
		&cManipulations::slotSmallPartRendered);
	connect(renderJob, &cRenderJob::signalSmallPartRendered, this,
		&cNavigatorWindow::slotSmallPartRendered);
	connect(renderJob, &cRenderJob::fullyRendered, this, &cNavigatorWindow::slotFullImageRendered);

	cRenderingConfiguration config;
	config.DisableNetRender();
	config.ForceFastPreview();
	config.EnableIgnoreErrors();

	WriteLog(QString("Starting rendering of %1").arg(renderJob->settingsFile), 1);
	if (!renderJob->Init(cRenderJob::still, config))
	{
		image->ReleaseImage();
		cErrorMessage::showMessage(
			QObject::tr("Cannot init renderJob, see log output for more information."),
			cErrorMessage::errorMessage);
		return;
	}

	QThread *thread = new QThread; // deleted by deleteLater()
	renderJob->moveToThread(thread);
	QObject::connect(thread, SIGNAL(started()), renderJob, SLOT(slotExecute()));
	QObject::connect(renderJob, SIGNAL(finished()), thread, SLOT(quit()));
	QObject::connect(renderJob, SIGNAL(finished()), renderJob, SLOT(deleteLater()));
	QObject::connect(thread, SIGNAL(finished()), thread, SLOT(deleteLater()));

	thread->setObjectName("RenderJob");
	renderJob->StartInThread(thread);
	manipulations->DecreaseNumberOfStartedRenders();
}

void cNavigatorWindow::StopRender()
{
	stopRequest = true;
}

void cNavigatorWindow::slotCameraMovementModeChanged(int index)
{
	ui->widgetRenderedImage->SetCameraMovementMode(index);
}

void cNavigatorWindow::slotMouseClickOnImage(int x, int y, Qt::MouseButton button) const
{
	RenderedImage::enumClickMode clickMode =
		RenderedImage::enumClickMode(mouseClickFunction.at(0).toInt());
	switch (clickMode)
	{
		case RenderedImage::clickMoveCamera:
		case RenderedImage::clickFogVisibility:
		case RenderedImage::clickDOFFocus:
		case RenderedImage::clickPlaceLight:
		case RenderedImage::clickGetJuliaConstant:
		case RenderedImage::clickPlacePrimitive:
		case RenderedImage::clickPlaceObject:
		case RenderedImage::clickPlaceRandomLightCenter:
		case RenderedImage::clickGetPoint:
		case RenderedImage::clickWrapLimitsAroundObject:
		{
			manipulations->SetByMouse(CVector2<double>(x, y), button, mouseClickFunction);
			break;
		}
		case RenderedImage::clickDoNothing:
		case RenderedImage::clickFlightSpeedControl:
			// nothing
			break;
	}
}

void cNavigatorWindow::slotMouseDragStart(int x, int y, Qt::MouseButtons buttons)
{
	RenderedImage::enumClickMode clickMode =
		RenderedImage::enumClickMode(mouseClickFunction.at(0).toInt());

	switch (clickMode)
	{
		case RenderedImage::clickMoveCamera:
		case RenderedImage::clickPlaceLight:
		case RenderedImage::clickPlaceObject:
		{
			if (gMainInterface->renderedImage->GetEnableClickModes())
			{
				manipulations->MouseDragStart(CVector2<double>(x, y), buttons, mouseClickFunction);
			}
			break;
		}
		default:
			// nothing
			break;
	}
}

void cNavigatorWindow::slotMouseDragFinish()
{
	manipulations->MouseDragFinish();
}

void cNavigatorWindow::slotMouseDragDelta(int dx, int dy)
{
	manipulations->MouseDragDelta(dx, dy);
}

void cNavigatorWindow::slotMouseWheelRotatedWithKeyOnImage(
	int x, int y, int delta, Qt::KeyboardModifiers keyModifiers)
{
	QList<QVariant> mode = mouseClickFunction;
	RenderedImage::enumClickMode clickMode = RenderedImage::enumClickMode(mode.at(0).toInt());
	switch (clickMode)
	{
		case RenderedImage::clickPlaceLight:
		{
			if (keyModifiers & Qt::AltModifier)
			{
				if (leftWidget)
				{
					if (cDockEffects *widgetEffects = dynamic_cast<cDockEffects *>(leftWidget))
					{
						double deltaLog = exp(delta * 0.001);
						double dist = widgetEffects->GetAuxLightManualPlacementDistance();
						dist *= deltaLog;
						widgetEffects->slotSetAuxLightManualPlacementDistance(dist);
					}
				}
			}
			else if (keyModifiers == Qt::NoModifier)
			{
				manipulations->MoveLightByWheel(delta);
			}
			break;
		}
		case RenderedImage::clickPlacePrimitive:
		{
			if (keyModifiers == Qt::NoModifier)
			{
				manipulations->MovePrimitiveByWheel(delta);
			}
			break;
		}
		case RenderedImage::clickPlaceObject:
		{
			if (keyModifiers == Qt::NoModifier)
			{
				manipulations->MoveObjectByWheel(delta, mode);
			}
			break;
		}
		case RenderedImage::clickMoveCamera:
		{
			Qt::MouseButton button = (delta > 0) ? Qt::LeftButton : Qt::RightButton;
			if (ui->toolButton_preciseRotation->isChecked())
			{
				delta /= 10.0;
			}
			mode.append(QVariant(delta));
			manipulations->SetByMouse(CVector2<double>(x, y), button, mode);
			break;
		}
		default: break;
	}
}

void cNavigatorWindow::slotButtonUseParameters()
{
	stopRequest = true;

	SynchronizeInterfaceWindow(ui->groupBox_navigator_options, params, qInterface::read);

	*sourceParams = *params;
	*sourceFractalParams = *fractalParams;
	gMainInterface->SynchronizeInterface(sourceParams, sourceFractalParams, qInterface::write);
	gMainInterface->StartRender();
	emit signalChangesAccepted();
	emit close();
}

void cNavigatorWindow::slotButtonUseParametersWithoutCamera()
{
	stopRequest = true;

	SynchronizeInterfaceWindow(ui->groupBox_navigator_options, params, qInterface::read);

	params->Copy("camera", sourceParams);
	params->Copy("target", sourceParams);
	params->Copy("camera_top", sourceParams);
	params->Copy("camera_distance_to_target", sourceParams);
	params->Copy("camera_rotation", sourceParams);
	params->Copy("sweet_spot_horizontal_angle", sourceParams);
	params->Copy("sweet_spot_vertical_angle", sourceParams);

	*sourceParams = *params;
	*sourceFractalParams = *fractalParams;
	gMainInterface->SynchronizeInterface(sourceParams, sourceFractalParams, qInterface::write);
	gMainInterface->StartRender();
	emit signalChangesAccepted();
	emit close();
}

void cNavigatorWindow::slotButtonCancel()
{
	stopRequest = true;
	emit close();
}

void cNavigatorWindow::closeEvent(QCloseEvent *event)
{
	stopRequest = true;
	gMainInterface->settings.setValue("navigatorWindowGeometry", saveGeometry());
	QWidget::closeEvent(event);
}

void cNavigatorWindow::slotSmallPartRendered(double time)
{
	lastRenderedTimeOfSmallPart = time;
}

void cNavigatorWindow::InitPeriodicRefresh()
{
	autoRefreshTimer = new QTimer(this);
	autoRefreshTimer->setSingleShot(true);
	connect(autoRefreshTimer, &QTimer::timeout, this, &cNavigatorWindow::slotPeriodicRefresh);
	autoRefreshTimer->start(500);
	autoRefreshEnabled = true;
}

void cNavigatorWindow::slotPeriodicRefresh()
{
	if (!manipulations->isDraggingStarted() && autoRefreshEnabled)
	{
		// check if something was changed in settings
		SynchronizeInterface(qInterface::read);
		cSettings tempSettings(cSettings::formatCondensedText);
		tempSettings.CreateText(params, fractalParams);
		QString newHash = tempSettings.GetHashCode();

		if (newHash != autoRefreshLastHash)
		{
			autoRefreshLastHash = newHash;
			stopRequest = true;
			StartRender();
		}
	}

	int period = lastRenderedTimeOfSmallPart * 1000 / 2;
	period = clamp(period, 10, 1000);
	autoRefreshTimer->start(period);
}

void cNavigatorWindow::slotDisablePeriodicRefresh()
{
	autoRefreshEnabled = false;
}

void cNavigatorWindow::slotReEnablePeriodicRefresh()
{
	SynchronizeInterface(qInterface::read);
	cSettings tempSettings(cSettings::formatCondensedText);
	tempSettings.CreateText(params, fractalParams);
	autoRefreshLastHash = tempSettings.GetHashCode();
	autoRefreshEnabled = true;
}

void cNavigatorWindow::SetMouseClickFunction(QList<QVariant> _clickMode)
{
	mouseClickFunction = _clickMode;
	int index = ui->comboBox_mouse_click_function->findData(mouseClickFunction);
	ui->comboBox_mouse_click_function->setCurrentIndex(index);
}

void cNavigatorWindow::slotChangedComboMouseClickFunction(int index)
{
	if (index >= 0) // if list is empty, then index = -1
	{
		QComboBox *comboBox = static_cast<QComboBox *>(sender());
		QList<QVariant> item = comboBox->itemData(index).toList();
		mouseClickFunction = item;
		ui->widgetRenderedImage->setClickMode(item);
	}
}

void cNavigatorWindow::slotRefreshMainImage()
{
	SynchronizeInterface(qInterface::read);
	std::unique_ptr<cRenderJob> renderJob(
		new cRenderJob(params, fractalParams, image, 1, &stopRequest, ui->widgetRenderedImage));
	renderJob->settingsFile = QFileInfo(systemData.lastSettingsFile).fileName();
	renderJob->RefreshPostEffects();
}

void cNavigatorWindow::slotChangedPreviewSize()
{
	StartRender();
}

void cNavigatorWindow::slotDarkGlowEnabled(int state)
{
	if (state)
	{
		ui->checkBox_navigator_reflections->setChecked(false);
		ui->checkBox_navigator_shadows->setChecked(false);
		ui->checkBox_navigator_volumetrics->setChecked(false);
	}
}

void cNavigatorWindow::slotFullImageRendered()
{
	if (lastIntSizeFactor > 1 && ui->comboBox_navigator_preview_quality->currentIndex() == 0
			&& params->Get<int>("opencl_mode") > 0 && !stopRequest)

	{
		forcedSizeFactor = lastIntSizeFactor / 2;
		StartRender();
	}
}

void cNavigatorWindow::slotKeyPressOnImage(QKeyEvent *event)
{
	currentKeyEvents.append(event->key());
	lastKeyEventModifiers = event->modifiers();
	slotKeyHandle();
	buttonPressTimer->start();
}

void cNavigatorWindow::slotKeyReleaseOnImage(QKeyEvent *event)
{
	currentKeyEvents.removeOne(event->key());

	lastKeyEventModifiers = event->modifiers();
	slotKeyHandle();
	buttonPressTimer->stop();
}

void cNavigatorWindow::slotButtonLongPress()
{
	slotKeyHandle();
}

void cNavigatorWindow::slotKeyHandle()
{
	if (currentKeyEvents.size() == 0) return;

	SynchronizeInterface(qInterface::read);

	bool render = false;

	for (int i = 0; i < currentKeyEvents.size(); i++)
	{
		enumShortcuts shortcut =
			cShortcuts::getShortcut(gPar.get(), currentKeyEvents.at(i), lastKeyEventModifiers);

		switch (shortcut)
		{
			case enumShortcuts::moveForward:
				manipulations->MoveCamera("bu_move_forward");
				render = true;
				break;
			case enumShortcuts::moveBackward:
				manipulations->MoveCamera("bu_move_backward");
				render = true;
				break;
			case enumShortcuts::moveLeft:
				manipulations->MoveCamera("bu_move_left");
				render = true;
				break;
			case enumShortcuts::moveRight:
				manipulations->MoveCamera("bu_move_right");
				render = true;
				break;
			case enumShortcuts::moveUp:
				manipulations->MoveCamera("bu_move_up");
				render = true;
				break;
			case enumShortcuts::moveDown:
				manipulations->MoveCamera("bu_move_down");
				render = true;
				break;
			case enumShortcuts::rotateLeft:
				manipulations->RotateCamera("bu_rotate_left");
				render = true;
				break;
			case enumShortcuts::rotateRight:
				manipulations->RotateCamera("bu_rotate_right");
				render = true;
				break;
			case enumShortcuts::rotateUp:
				manipulations->RotateCamera("bu_rotate_up");
				render = true;
				break;
			case enumShortcuts::rotateDown:
				manipulations->RotateCamera("bu_rotate_down");
				render = true;
				break;
			case enumShortcuts::rollLeft:
				manipulations->RotateCamera("bu_rotate_roll_left");
				render = true;
				break;
			case enumShortcuts::rollRight:
				manipulations->RotateCamera("bu_rotate_roll_right");
				render = true;
				break;
			case enumShortcuts::render:
				currentKeyEvents.removeOne(currentKeyEvents.at(i)); // long press not allowed
				StartRender();
				break;
			case enumShortcuts::stop:
				currentKeyEvents.removeOne(currentKeyEvents.at(i)); // long press not allowed
				stopRequest = true;
				break;

			default: break;
		}
	}

	SynchronizeInterface(qInterface::write);

	if (render)
	{
		StartRender();
	}
}
