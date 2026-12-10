#include "linechart-widget.h"

#include <QPainterPath>
#include <QLinearGradient>
#include <QFontMetricsF>
#include <cmath>

namespace vpp {

// 与 style.qss 的浅色主题保持一致
const QColor kTextColor(107,114,128);      // #6B7280 刻度文字
const QColor kAxisColor(226,232,240);      // #E2E8F0 轴线
const QColor kGridColor(240,243,248);      // #F0F3F8 网格
const QColor kLinePrimary(37,99,235);      // #2563EB 主曲线
const QColor kLineSecondary(148,163,184);  // #94A3B8 基线
const QColor kMissingPoint(220,38,38);     // #DC2626 缺失点

LineChartWidget::LineChartWidget(QWidget *parent)
    : QWidget{parent}
{
    setMinimumHeight(180);
    setMouseTracking(true);

}

void LineChartWidget::drawLine(QPainter &painter, const QVector<double> &values, const QColor &color, const QRectF &plotRect, double vmin, double vmax)
{
    // 避免除数为0
    if(values.isEmpty()) return ;

    const double span = vmax - vmin;
    const double stepX = plotRect.width() / values.size();

    painter.setPen(QPen(color,1.5));
    painter.setRenderHint(QPainter::Antialiasing,true);

    // 逐段画折线
    bool penDown = false;
    double preX = 0.0;
    double preY = 0.0;
    for(int i=0;i<values.size();i++){
        const double v = values[i];
        if(std::isnan(v)){
            penDown=false;// 抬起画笔，形成断电
            continue;
        }else{
            // 有效值
            double x = plotRect.left() + i*stepX;
            double y = plotRect.bottom() - (v-vmin)/span*plotRect.height(); // (x-vmin)/span表示该点占据整个Rect高度的多少部分;
            if(penDown)
            {
                painter.drawLine(QPointF(preX,preY),QPointF(x,y));
            }
            preX = x;
            preY = y;
            penDown = true;
        }
    }
}

void LineChartWidget::drawMissingPoints(QPainter &painter, const QRectF &plotRect, double vmin, double vmax)
{
    if(m_points.isEmpty())return ;

    const double stepX = plotRect.width() / m_points.size();

    for(int i=0;i<m_points.size();i++){
        const double v = m_points[i].price;
        if(std::isnan(v)){// 缺失点
            // 绘制缺失标志->叉
            double x = plotRect.left() + i*stepX;
            double y = plotRect.top() + plotRect.height()*0.12; // (x-vmin)/span表示该点占据整个Rect高度的多少部分;
            const double r=5;
            painter.setPen(QPen(kMissingPoint,5.0));
            painter.drawLine(QPointF(x-r,y-r),QPointF(x+r,y+r));
            painter.drawLine(QPointF(x-r,y+r),QPointF(x+r,y-r));
        }
    }
}

void LineChartWidget::reshapeSize(double h, double w)
{
    if(h==0 && w==0){
        // const QRectF plotRect = QRectF(50,50,qMax(10.0,width()-76.0),qMax(10.0,height()-72.0));
        m_plotRect.setWidth(qMax(10.0,width()-76.0));
        m_plotRect.setHeight(qMax(10.0,height()-72.0));
    }else{
        m_plotRect.setHeight(h);
        m_plotRect.setWidth(w);
    }
    update();
}

void LineChartWidget::resetHeight(double h)
{
    if(h == -1){
        m_plotRect.setHeight(qMax(10.0,height()-0.0));
    }else{
        m_plotRect.setHeight(h);
    }
    update();
}

void LineChartWidget::resetWidth(double w)
{
    if(w == -1){
        m_plotRect.setWidth(qMax(10.0,width()-0.0));
    }else{
        m_plotRect.setWidth(w);
    }
    update();
}

void LineChartWidget::setTitle(const QString &title)
{
    m_title = title;
}

void LineChartWidget::setData(const QVector<SamplePoint> &points)
{
    // 重置曲线图所有参数
    m_points = points;
    m_baseline.clear();
    m_currents.clear();
    m_hoverIndex = -1;
    update();// 重绘版面要用update而不是reprint
}

void LineChartWidget::clearData()
{

    m_points.clear();
    m_baseline.clear();
    m_currents.clear();
    update();
}

void LineChartWidget::setCurrents(const QVector<double> &currents)
{
    m_currents = currents;
    update();
}

void LineChartWidget::setBaseLine(const QVector<double> &baseline)
{
    m_baseline = baseline;
    update();
}

void LineChartWidget::setyUnit(const QString& yUnit)
{
    m_yUint = yUnit;
    update();
}

void LineChartWidget::setType(LineChartType type)
{
    m_type = type;
}

void LineChartWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event); // 调用paintEvent,去除警告类的报错
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    // 背景不填充：卡片本身是白底，图表随卡片走

    // 绘图区：左侧留刻度，底部留时间标签
    const QRectF plotRect(60, 26,
                          qMax(10.0, width() - 76.0),
                          qMax(10.0, height() - 54.0));
    m_plotRect = plotRect;   // 供 mouseMoveEvent 复用，避免两处算出的坐标系不一致

    QFont tickFont = painter.font();
    tickFont.setPointSizeF(7.5);
    QFont unitFont = painter.font();
    unitFont.setPointSizeF(8.0);

    if(!m_title.isEmpty()){
        painter.setFont(unitFont);
        painter.setPen(kTextColor);
        painter.drawText(QRectF(0, 2, width(), 18), Qt::AlignLeft|Qt::AlignVCenter, m_title);
    }

    if(m_points.isEmpty()){
        painter.setFont(tickFont);
        painter.setPen(QColor(156,163,175));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无数据"));
        return ;
    }

    // ---- 纵轴范围只统计“实际绘制的序列” ----
    double vmin = std::numeric_limits<double>::max();
    double vmax = std::numeric_limits<double>::lowest();   // min() 是最小正数，不是最小负数
    auto consider = [&](double v){
        if(std::isnan(v)) return ;
        vmin = qMin(vmin,v);
        vmax = qMax(vmax,v);
    };

    if(m_type == LineChartType::POWER){
        for(double v : m_baseline) consider(v);
        for(double v : m_currents) consider(v);
    }else{
        for(const SamplePoint &p: m_points) consider(p.price);
    }

    if(vmin > vmax){          // 序列全为 NaN 时的兜底
        vmin = 0.0;
        vmax = 1.0;
    }
    if(vmin == vmax){
        // 恒定值序列：按量级给一个紧凑的上下浮动，避免图表显得大片空白
        const double pad = qMax(0.5, qAbs(vmin) * 0.1);
        vmin -= pad;
        vmax += pad;
    }else{
        const double margin = (vmax - vmin) * 0.08;   // 上下留白，避免曲线贴边
        vmin -= margin;
        vmax += margin;
    }

    // 取整刻度：让标签落在 200 / 400 / 600 这类整齐数值上
    auto niceStep = [](double raw){
        if(raw <= 0.0) return 1.0;
        const double expv = std::floor(std::log10(raw));
        const double base = std::pow(10.0, expv);
        const double f = raw / base;
        double mult = 10.0;
        if(f <= 1.0)      mult = 1.0;
        else if(f <= 2.0) mult = 2.0;
        else if(f <= 5.0) mult = 5.0;
        return mult * base;
    };

    double tickStep = niceStep((vmax - vmin) / 4.0);
    double axisMin = std::floor(vmin / tickStep) * tickStep;
    double axisMax = std::ceil(vmax / tickStep) * tickStep;
    int gridCount = qBound(2, int(qRound((axisMax - axisMin) / tickStep)), 8);
    tickStep = (axisMax - axisMin) / gridCount;   // 重新均分，消掉浮点余数
    vmin = axisMin;
    vmax = axisMax;

    int tickDecimals = 0;
    if(tickStep < 1.0)       tickDecimals = 2;
    else if(tickStep < 10.0) tickDecimals = 1;

    const int n = m_points.size();
    const double stepX = plotRect.width() / n;
    auto xOf = [&](int i){ return plotRect.left() + (i + 0.5) * stepX; };
    auto yOf = [&](double v){
        return plotRect.bottom() - (v - vmin) / (vmax - vmin) * plotRect.height();
    };

    // ---- 网格 + 纵轴刻度 ----
    for(int g = 0; g <= gridCount; ++g){
        const double y = plotRect.top() + plotRect.height() * g / gridCount;
        painter.setPen(QPen(g == gridCount ? kAxisColor : kGridColor, 1));
        painter.drawLine(QPointF(plotRect.left(), y), QPointF(plotRect.right(), y));

        const double v = vmax - (vmax - vmin) * g / gridCount;
        painter.setFont(tickFont);
        painter.setPen(kTextColor);
        painter.drawText(QRectF(0, y-8, 52, 16), Qt::AlignRight|Qt::AlignVCenter,
                         QStringLiteral("%1").arg(v, 0, 'f', tickDecimals));
    }

    // 纵轴单位
    painter.setFont(unitFont);
    painter.setPen(QColor(156,163,175));
    painter.drawText(QRectF(0, 4, 52, 14), Qt::AlignRight|Qt::AlignVCenter, m_yUint);

    // 横轴小时标签
    const int xStep = (n > 12) ? 4 : 2;
    for(int i=0;i<n;i+=xStep){
        painter.setFont(tickFont);
        painter.setPen(kTextColor);
        painter.drawText(QRectF(xOf(i)-26, plotRect.bottom()+6, 52, 16), Qt::AlignCenter,
                         QStringLiteral("%1:00").arg(m_points[i].hour, 2, 10, QLatin1Char('0')));
    }

    // ---- 主序列选择：电价图取电价，功率图取方案购电 ----
    QVector<double> priceFallback;
    const QVector<double> *mainSeries = nullptr;
    if(m_type == LineChartType::PRICE){
        if(!m_baseline.isEmpty()){
            mainSeries = &m_baseline;
        }else{
            priceFallback.reserve(n);
            for(const SamplePoint &p : m_points) priceFallback.append(p.price);
            mainSeries = &priceFallback;
        }
    }else if(!m_currents.isEmpty()){
        mainSeries = &m_currents;
    }

    // 折线路径（NaN 处断开，不与其他点相连）
    auto seriesPath = [&](const QVector<double> &vals){
        QPainterPath path;
        bool started = false;
        for(int i=0;i<vals.size() && i<n;i++){
            const double v = vals[i];
            if(std::isnan(v)){ started = false; continue; }
            const QPointF p(xOf(i), yOf(v));
            if(!started){ path.moveTo(p); started = true; }
            else path.lineTo(p);
        }
        return path;
    };

    // 面积路径（同样在缺失点处收口）
    auto areaPathFor = [&](const QVector<double> &vals){
        QPainterPath path;
        bool open = false;
        int lastValid = -1;
        for(int i=0;i<vals.size() && i<n;i++){
            const double v = vals[i];
            if(std::isnan(v)){
                if(open && lastValid >= 0){
                    path.lineTo(QPointF(xOf(lastValid), plotRect.bottom()));
                    path.closeSubpath();
                    open = false;
                }
                continue;
            }
            const QPointF p(xOf(i), yOf(v));
            if(!open){
                path.moveTo(QPointF(p.x(), plotRect.bottom()));
                path.lineTo(p);
                open = true;
            }else{
                path.lineTo(p);
            }
            lastValid = i;
        }
        if(open && lastValid >= 0){
            path.lineTo(QPointF(xOf(lastValid), plotRect.bottom()));
            path.closeSubpath();
        }
        return path;
    };

    if(mainSeries && mainSeries->size() > 1){
        painter.save();
        painter.setPen(Qt::NoPen);
        QLinearGradient grad(0, plotRect.top(), 0, plotRect.bottom());
        grad.setColorAt(0.0, QColor(37,99,235,44));
        grad.setColorAt(1.0, QColor(37,99,235,0));
        painter.setBrush(grad);
        painter.drawPath(areaPathFor(*mainSeries));
        painter.restore();
    }

    // 基线（功率图用灰色虚线）
    if(m_type == LineChartType::POWER && m_baseline.size() > 1){
        QPen basePen(kLineSecondary, 1.6, Qt::DashLine);
        basePen.setCapStyle(Qt::RoundCap);
        painter.setPen(basePen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(seriesPath(m_baseline));
    }

    // 主曲线
    if(mainSeries && mainSeries->size() > 1){
        QPen mainPen(kLinePrimary, 2.0);
        mainPen.setCapStyle(Qt::RoundCap);
        mainPen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(mainPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(seriesPath(*mainSeries));
    }

    // 缺失点：竖虚线 + 红叉
    if(m_type == LineChartType::PRICE){
        for(int i=0;i<n;i++){
            if(!std::isnan(m_points[i].price)) continue;
            const double x = xOf(i);
            painter.setPen(QPen(QColor(220,38,38,70), 1, Qt::DotLine));
            painter.drawLine(QPointF(x, plotRect.top()), QPointF(x, plotRect.bottom()));

            painter.setPen(QPen(kMissingPoint, 2.0));
            const double y = plotRect.top() + 18;
            const double r = 4;
            painter.drawLine(QPointF(x-r,y-r), QPointF(x+r,y+r));
            painter.drawLine(QPointF(x-r,y+r), QPointF(x+r,y-r));
        }
    }

    // ---- 悬停提示 ----
    if(m_hoverIndex >= 0 && m_hoverIndex < n){
        const int i = m_hoverIndex;
        double v = std::numeric_limits<double>::quiet_NaN();
        if(mainSeries && i < mainSeries->size()) v = (*mainSeries)[i];
        if(std::isnan(v)) v = m_points[i].price;

        const double x = xOf(i);
        painter.setPen(QPen(QColor(37,99,235,90), 1, Qt::DashLine));
        painter.drawLine(QPointF(x, plotRect.top()), QPointF(x, plotRect.bottom()));

        if(!std::isnan(v)){
            const QPointF p(x, yOf(v));
            painter.setPen(QPen(Qt::white, 2));
            painter.setBrush(kLinePrimary);
            painter.drawEllipse(p, 4.5, 4.5);

            const QString text = QStringLiteral("%1:00   %2 %3")
                                     .arg(m_points[i].hour, 2, 10, QLatin1Char('0'))
                                     .arg(v, 0, 'f', tickDecimals)
                                     .arg(m_yUint);
            painter.setFont(tickFont);
            const QFontMetricsF fm(tickFont);
            const double tw = fm.horizontalAdvance(text) + 22;
            const double th = 26.0;
            double bx = p.x() + 14;
            if(bx + tw > width() - 6) bx = p.x() - tw - 14;
            const double by = qMax(plotRect.top() + 4.0, p.y() - th - 12);
            const QRectF bubble(bx, by, tw, th);

            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(31,41,55,235));
            painter.drawRoundedRect(bubble, 7, 7);
            painter.setPen(QColor(249,250,251));
            painter.drawText(bubble, Qt::AlignCenter, text);
        }
    }
}

void LineChartWidget::mouseMoveEvent(QMouseEvent* event)
{
    if(m_points.isEmpty() || m_plotRect.width() <= 0) return ;

    if(!m_plotRect.contains(event->position())){
        if(m_hoverIndex != -1){
            m_hoverIndex = -1;
            update();
        }
        return ;
    }

    const double stepX = m_plotRect.width() / m_points.size();
    int idx = int((event->position().x() - m_plotRect.left()) / stepX);
    idx = qBound(0,idx,m_points.size()-1);

    if(idx!=m_hoverIndex){
        m_hoverIndex = idx;
        update();
        emit pointHovered(m_points[idx].hour,m_points[idx].price);
    }
}

void LineChartWidget::leaveEvent(QEvent *event)
{
    if(m_hoverIndex != -1){
        m_hoverIndex = -1;
        update();
    }
    // QWidget::leaveEvent(event);
}

QSize LineChartWidget::sizeHint() const
{
    return QSize(420,220);
}
}

