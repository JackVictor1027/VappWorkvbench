#ifndef LINECHARWIDGET_H
#define LINECHARWIDGET_H

#include <QWidget>
#include <QEvent>
#include <QVector>
#include <QString>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <qminmax.h>
#include "../../core/Type.h"

namespace vpp {

// 图表控件只接收数据，不能自己生成业务数值
// 横轴显示小时，纵轴注明元/Wh，样例缺失点不得用0练成加曲线
// 缺失点（NaN）按断点处理，分段绘制，不与其他点相连。
class LineChartWidget : public QWidget
{
    Q_OBJECT
public:
    enum class LineChartType{
        POWER, // 购电曲线(MW)
        PRICE,// 电价曲线(元/MWh)
    };
    explicit LineChartWidget(QWidget *parent = nullptr);

    void drawLine(QPainter& painter,const QVector<double>& values,const QColor& color,
                  const QRectF& plotRect, double vmin,double vmax);
    void drawMissingPoints(QPainter& painter,const QRectF& plotRect,double vmin,double vamx);

    // -1表示设为最大尺寸
    // 0表示设为默认尺寸
    void reshapeSize(double height,double width);
    void resetHeight(double height);
    void resetWidth(double width);

    void setTitle(const QString& title);
    void setData(const QVector<SamplePoint>& points);
    void clearData();
    void setBaseLine(const QVector<double>& baseline);
    void setCurrents(const QVector<double>& currents);
    void setyUnit(const QString& yUnit);
    void setType(LineChartType type);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event)override;
    QSize sizeHint() const override;

private:
    int m_hoverIndex = -1;
    QRectF m_plotRect;
    LineChartType m_type = LineChartType::POWER;
    QVector<SamplePoint> m_points;
    QVector<double> m_baseline;
    QVector<double> m_currents;
    QString m_title;
    QString m_yUint = QStringLiteral("元/MWh");

signals:
    void pointHovered(int hour,double price);
};
}

#endif // LINECHARWIDGET_H
