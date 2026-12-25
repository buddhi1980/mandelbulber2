/*
 * fractal_calculation_parameters.cpp
 *
 *  Created on: 19 kwi 2026
 *      Author: krzysztof
 */

#include "fractal_calculation_parameters.h"
#include "ui_fractal_calculation_parameters.h"

#include <QComboBox>

#include "src/rendered_image_widget.hpp"

cFractalCalculationParameters::cFractalCalculationParameters(QWidget *parent)
		: QWidget(parent), cMyWidgetWithParams(), ui(new Ui::cFractalCalculationParameters)
{
	ui->setupUi(this);
	connect(ui->pushButton_get_julia_constant, &QPushButton::clicked, this,
		&cFractalCalculationParameters::onGetJuliaConstantClicked);
}

// Switches the mouse click function combo to "Get Julia constant" (same entry as built
// by cInterface::ComboMouseClickUpdate). Changing the combo index also updates the click
// mode of the render image widget through the main window slot.
void cFractalCalculationParameters::onGetJuliaConstantClicked()
{
	if (mouseFunctionComboWidget == nullptr) return;

	QList<QVariant> item;
	item.append(int(RenderedImage::clickGetJuliaConstant));

	int index = mouseFunctionComboWidget->findData(item);
	if (index >= 0) mouseFunctionComboWidget->setCurrentIndex(index);
}

cFractalCalculationParameters::~cFractalCalculationParameters()
{
	delete ui;
}
