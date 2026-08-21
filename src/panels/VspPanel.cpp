#include "VspPanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QHeaderView>

namespace vsp {

VspPanel::VspPanel(Project *proj, QWidget *parent) : QWidget(parent), m_proj(proj) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    // ---- 井轨迹 ----
    auto *gbWell = new QGroupBox(QStringLiteral("井轨迹"));
    auto *fw = new QFormLayout(gbWell);
    m_whX = new QDoubleSpinBox; m_whX->setRange(-20000, 40000); m_whX->setDecimals(1);
    m_whY = new QDoubleSpinBox; m_whY->setRange(-20000, 40000); m_whY->setDecimals(1);
    m_whX->setValue(proj->well.wellheadX); m_whY->setValue(proj->well.wellheadY);
    m_deviated = new QCheckBox(QStringLiteral("定向井（造斜段 smoothstep）"));
    m_devAz = new QDoubleSpinBox; m_devAz->setRange(0, 360); m_devAz->setValue(90);
    m_devAz->setSuffix(QStringLiteral(" °"));
    m_devOffset = new QDoubleSpinBox; m_devOffset->setRange(0, 10000); m_devOffset->setValue(600);
    m_devOffset->setSuffix(QStringLiteral(" m"));
    m_kop = new QDoubleSpinBox; m_kop->setRange(0, 10000); m_kop->setValue(300);
    m_kop->setSuffix(QStringLiteral(" m"));
    auto *btnWell = new QPushButton(QStringLiteral("应用井轨迹"));
    fw->addRow(QStringLiteral("井口 X"), m_whX);
    fw->addRow(QStringLiteral("井口 Y"), m_whY);
    fw->addRow(m_deviated);
    fw->addRow(QStringLiteral("方位"), m_devAz);
    fw->addRow(QStringLiteral("靶点位移"), m_devOffset);
    fw->addRow(QStringLiteral("造斜点深"), m_kop);
    fw->addRow(btnWell);
    root->addWidget(gbWell);

    // ---- 检波器 ----
    auto *gbGeo = new QGroupBox(QStringLiteral("检波器排列（沿井按垂深）"));
    auto *fg = new QFormLayout(gbGeo);
    m_geoTop = new QDoubleSpinBox; m_geoTop->setRange(0, 20000); m_geoTop->setValue(1200);
    m_geoTop->setSuffix(QStringLiteral(" m"));
    m_geoBottom = new QDoubleSpinBox; m_geoBottom->setRange(0, 20000); m_geoBottom->setValue(2800);
    m_geoBottom->setSuffix(QStringLiteral(" m"));
    m_geoCount = new QSpinBox; m_geoCount->setRange(1, 500); m_geoCount->setValue(34);
    auto *btnGeo = new QPushButton(QStringLiteral("应用检波器排列"));
    fg->addRow(QStringLiteral("顶部深度"), m_geoTop);
    fg->addRow(QStringLiteral("底部深度"), m_geoBottom);
    fg->addRow(QStringLiteral("级数"), m_geoCount);
    fg->addRow(btnGeo);
    root->addWidget(gbGeo);

    // ---- 炮点 ----
    auto *gbShot = new QGroupBox(QStringLiteral("炮点"));
    auto *vs = new QVBoxLayout(gbShot);
    m_shotTable = new QTableWidget(0, 3);
    m_shotTable->setHorizontalHeaderLabels({QStringLiteral("炮"), QStringLiteral("X (m)"), QStringLiteral("Y (m)")});
    m_shotTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_shotTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shotTable->setMaximumHeight(160);
    vs->addWidget(m_shotTable);
    auto *hs = new QHBoxLayout;
    m_pickBtn = new QPushButton(QStringLiteral("🎯 在 3D 视图中点击添加"));
    m_pickBtn->setCheckable(true);
    auto *btnDel = new QPushButton(QStringLiteral("删除所选"));
    auto *btnClear = new QPushButton(QStringLiteral("清空"));
    hs->addWidget(m_pickBtn); hs->addWidget(btnDel); hs->addWidget(btnClear);
    vs->addLayout(hs);
    // 炮线
    auto *hl = new QHBoxLayout;
    m_lineX1 = new QDoubleSpinBox; m_lineY1 = new QDoubleSpinBox;
    m_lineX2 = new QDoubleSpinBox; m_lineY2 = new QDoubleSpinBox;
    for (auto *s : {m_lineX1, m_lineY1, m_lineX2, m_lineY2}) { s->setRange(-20000, 40000); s->setDecimals(0); s->setMaximumWidth(80); }
    m_lineX1->setValue(500); m_lineY1->setValue(2000);
    m_lineX2->setValue(3500); m_lineY2->setValue(2000);
    m_lineN = new QSpinBox; m_lineN->setRange(2, 200); m_lineN->setValue(7);
    auto *btnLine = new QPushButton(QStringLiteral("生成炮线"));
    hl->addWidget(new QLabel(QStringLiteral("从"))); hl->addWidget(m_lineX1); hl->addWidget(m_lineY1);
    hl->addWidget(new QLabel(QStringLiteral("到"))); hl->addWidget(m_lineX2); hl->addWidget(m_lineY2);
    hl->addWidget(new QLabel(QStringLiteral("数"))); hl->addWidget(m_lineN);
    hl->addWidget(btnLine);
    vs->addLayout(hl);
    root->addWidget(gbShot);
    root->addStretch();

    // ---- 信号 ----
    connect(btnWell, &QPushButton::clicked, this, [this] {
        m_proj->well.wellheadX = m_whX->value();
        m_proj->well.wellheadY = m_whY->value();
        m_proj->rebuildWell(m_deviated->isChecked(), m_devAz->value(),
                            m_devOffset->value(), m_kop->value());
    });
    connect(btnGeo, &QPushButton::clicked, this, [this] {
        m_proj->rebuildGeophones(m_geoTop->value(), m_geoBottom->value(), m_geoCount->value());
    });
    connect(m_pickBtn, &QPushButton::toggled, this, &VspPanel::pickShotsToggled);
    connect(btnDel, &QPushButton::clicked, this, [this] {
        int row = m_shotTable->currentRow();
        if (row >= 0 && row < m_proj->shots.size()) m_proj->removeShot(m_proj->shots[row].id);
    });
    connect(btnClear, &QPushButton::clicked, this, [this] { m_proj->clearShots(); });
    connect(btnLine, &QPushButton::clicked, this, [this] {
        int n = m_lineN->value();
        for (int i = 0; i < n; ++i) {
            double t = n > 1 ? double(i) / (n - 1) : 0;
            m_proj->addShot(m_lineX1->value() + t * (m_lineX2->value() - m_lineX1->value()),
                            m_lineY1->value() + t * (m_lineY2->value() - m_lineY1->value()));
        }
        emit statusMessage(QStringLiteral("已生成 %1 炮炮线").arg(n));
    });
    connect(m_proj, &Project::geometryChanged, this, &VspPanel::refreshShots);
    refreshShots();
}

void VspPanel::onShotPicked(double x, double y) {
    m_proj->addShot(x, y);
    emit statusMessage(QStringLiteral("添加炮点 S%1 (X=%2, Y=%3)")
                           .arg(m_proj->shots.last().id).arg(int(x)).arg(int(y)));
}

void VspPanel::refreshShots() {
    m_shotTable->setRowCount(m_proj->shots.size());    for (int i = 0; i < m_proj->shots.size(); ++i) {
        const auto &s = m_proj->shots[i];
        auto mk = [&](int c, const QString &t) {
            auto *it = new QTableWidgetItem(t);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            m_shotTable->setItem(i, c, it);
        };
        mk(0, s.name);
        mk(1, QString::number(int(s.x)));
        mk(2, QString::number(int(s.y)));
    }
}

void VspPanel::syncWellUi() {
    m_whX->setValue(m_proj->well.wellheadX);
    m_whY->setValue(m_proj->well.wellheadY);
    refreshShots();
}

} // namespace vsp
