#include "mockdata-service.h"

namespace vpp {

MockDataService::MockDataService() {}

SceneData MockDataService::buildDataFromScene(Scene scene)
{
    SceneData sceneData;
    sceneData.scene = scene;
    sceneData.date = QStringLiteral("2026-10-08");

    sceneData.points.reserve(K_HOURS);
    for(int i=0;i<24;i++)
    {
        SamplePoint p;
        p.hour = i;
        p.baselinePower = BASELINE_POWER;// 基线购电-不调节购电

        switch (scene)
        {
        case Scene::NormalDay:
            if(i>=0&&i<=6)p.price=300.0;
            else if(i>=18&&i<=20)p.price=800.0;
            else p.price=500.0;
            break;
        case Scene::EveningPeak:
            if(i>=0&&i<=6)p.price=300.0;
            else if(i>=18&&i<=20)p.price=1100.0;
            else p.price=500.0;
            break;
        case Scene::DataError:
            if(i>=0&&i<=6)p.price=300.0;
            else if(i>=18&&i<=20)p.price=1100.0;
            else if(i==12){// 12时电价设为空，不可被上方赋值链覆盖
                p.price=std::numeric_limits<double>::quiet_NaN();
            }
            else p.price=500.0;
            break;
        }

        sceneData.points.append(p);
    }

    return sceneData;
}


double MockDataService::getStrategyPower(Strategy strategy, const SamplePoint &p)
{
    double cost = BASELINE_POWER;
    if(strategy == Strategy::NoAdjust) cost = BASELINE_POWER;
    else if(strategy == Strategy::Storage){
        if(p.hour>=10 && p.hour<=12)cost = 7.0;
        else if(p.hour>=18 && p.hour<=20)cost = 3.0;
        else cost = BASELINE_POWER;
    }else if(strategy == Strategy::Combine){
        if(p.hour>=10 && p.hour<=12)cost = 7.0;
        else if(p.hour>=18 && p.hour<=20)cost = 2.0;
        else if(p.hour>=13 && p.hour<=15)cost = 6.0;
        else cost = BASELINE_POWER;
    }
    return cost;
}

double MockDataService::computeCost(const QVector<SamplePoint> &points, const QVector<double> &power)
{
    // 载入前检查时段数量一致、价格和功率为有效数字
    if(points.size() != power.size()){
        qCritical()<<"时段数量不一致";
        return 0.0;
    }

    double total = 0.0;

    for(int i=0;i<K_HOURS;i++){ // 00:00-23:00
        // 如果有缺失项，绝对不可以0处理
        if(std::isnan(points[i].price) || (std::isnan(power[i])))continue;
        total += points[i].price*power[i]*(60/K_HOURS_STEP);
    }
    return total;
}

PlanData MockDataService::buildPlan(Scene scene, Strategy strategy)
{
    SceneData sceneData = buildDataFromScene(scene);
    PlanData planData;

    planData.scene = scene;
    planData.strategy = strategy;
    planData.points = sceneData.points;
    planData.sampleDate = QStringLiteral("2026-10-08");

    // 分别计算基线购电 和 策略购电
    QVector<double> baselinePower(K_HOURS);
    QVector<double> strategyPower(K_HOURS);

    for(int i=0;i<K_HOURS;i++){
        auto &p = planData.points[i];

        baselinePower[i] = p.baselinePower;
        strategyPower[i] = getStrategyPower(strategy,p);
    }

    planData.currentPower = strategyPower;

    planData.baselineCost = computeCost(planData.points,baselinePower);
    planData.currentCost = computeCost(planData.points,strategyPower);
    planData.saving = planData.baselineCost - planData.currentCost;

    return planData;
}

}