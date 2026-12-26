/*
 * fractal_calculation_parameters.h
 *
 *  Created on: 19 kwi 2026
 *      Author: krzysztof
 */

#ifndef MANDELBULBER2_QT_FRACTAL_CALCULATION_PARAMETERS_H_
#define MANDELBULBER2_QT_FRACTAL_CALCULATION_PARAMETERS_H_

#include <QWidget>
#include "my_widget_with_params.h"

namespace Ui
{
class cFractalCalculationParameters;
}

class cFractalCalculationParameters : public QWidget, public cMyWidgetWithParams
{
	Q_OBJECT
public:
	cFractalCalculationParameters(QWidget *parent = nullptr);
	~cFractalCalculationParameters() override;

private slots:
	// Activates the "Get Julia constant" mouse click function; the next click on the
	// rendered image writes the picked point to the node_NNNN_julia_c parameter of the
	// currently selected objects-tree node (handled by cManipulations::SetByMouse).
	void onGetJuliaConstantClicked();

private:
	Ui::cFractalCalculationParameters *ui;
};

#endif /* MANDELBULBER2_QT_FRACTAL_CALCULATION_PARAMETERS_H_ */
