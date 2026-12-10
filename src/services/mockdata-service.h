#ifndef MOCKDATA_SERVICE_H
#define MOCKDATA_SERVICE_H

#include "../core/Type.h"
#include <qDebug>

namespace vpp{

class MockDataService
{
public:
    MockDataService();

    static SceneData buildDataFromScene(Scene scene);

    static PlanData buildPlan(Scene scene,Strategy strategy);

    static double getStrategyPower(Strategy strategy,const SamplePoint& p);

    static double computeCost(const QVector<SamplePoint>& points,const QVector<double> &power);
private:
    static constexpr int K_HOURS = 24;
    static constexpr double BASELINE_POWER = 5.0;
    static constexpr int K_HOURS_STEP = 60; // 单位-分钟
};

}
#endif // MOCKDATA_SERVICE_H
