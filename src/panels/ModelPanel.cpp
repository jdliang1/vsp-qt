#include "ModelPanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QLabel>
#include <QHeaderView>
#include <QColorDialog>

namespace vsp {

static QDoubleSpinBox *dsp(double val, double lo, double hi, double step, const QString &suffix = {}) {
    auto *s = new QDoubleSpinBox;
    s->setRange(lo, hi); s->setValue(val); s->setSingleStep(step);
    if (!suffix.isEmpty()) s->setSuffix(suffix);
    s->setDecimals(1);
    return s;
}

ModelPanel::ModelPanel(Project *proj, QWidget *parent) : QWidget(parent), m_proj(proj) {
    buildUi();
    refresh();
    connect(m_proj, &Project::modelChanged, this, &ModelPanel::refresh);
}

void ModelPanel::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    // ---- 地层表 ----
    auto *gbLayers = new QGroupBox(QStringLiteral("地层（自上而下）"));
    auto *vl = new QVBoxLayout(gbLayers);
    m_table = new QTableWidget(0, 4);
    m_table->setHorizontalHeaderLabels({QStringLiteral("名称"), QStringLiteral("Vp (m/s)"),
                                        QStringLiteral("密度"), QStringLiteral("颜色")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    vl->addWidget(m_table);
    auto *hb = new QHBoxLayout;
    auto *btnAdd = new QPushButton(QStringLiteral("＋ 添加层"));
    auto *btnDel = new QPushButton(QStringLiteral("－ 删除所选层"));
    hb->addWidget(btnAdd); hb->addWidget(btnDel); hb->addStretch();
    vl->addLayout(hb);
    auto *rhoNote = new QLabel(QStringLiteral(
        "注：正演为常密度声波方程，密度暂不参与计算（仅显示与后续扩展用）。"));
    rhoNote->setStyleSheet("color:#8a919e");
    rhoNote->setWordWrap(true);
    vl->addWidget(rhoNote);
    root->addWidget(gbLayers);

    // ---- 界面生成器 ----
    auto *gbIf = new QGroupBox(QStringLiteral("界面形态生成"));
    auto *vf = new QVBoxLayout(gbIf);
    auto *row1 = new QHBoxLayout;
    m_ifCombo = new QComboBox;
    m_genKind = new QComboBox;
    m_genKind->addItems({QStringLiteral("水平"), QStringLiteral("倾斜"),
                         QStringLiteral("穹窿"), QStringLiteral("向斜"),
                         QStringLiteral("正弦起伏")});
    row1->addWidget(new QLabel(QStringLiteral("界面:")));
    row1->addWidget(m_ifCombo, 1);
    row1->addWidget(m_genKind, 1);
    vf->addLayout(row1);

    m_genParams = new QStackedWidget;
    { // flat
        auto *w = new QWidget; auto *f = new QFormLayout(w);
        m_flatDepth = dsp(1000, 0, 20000, 50, QStringLiteral(" m"));
        f->addRow(QStringLiteral("深度"), m_flatDepth);
        m_genParams->addWidget(w);
    }
    { // dip
        auto *w = new QWidget; auto *f = new QFormLayout(w);
        m_dipDepth = dsp(1000, 0, 20000, 50, QStringLiteral(" m"));
        m_dipDeg = dsp(5, -60, 60, 1, QStringLiteral(" °"));
        m_dipAz = dsp(90, 0, 360, 5, QStringLiteral(" °"));
        f->addRow(QStringLiteral("基准深度"), m_dipDepth);
        f->addRow(QStringLiteral("倾角"), m_dipDeg);
        f->addRow(QStringLiteral("倾向方位"), m_dipAz);
        m_genParams->addWidget(w);
    }
    { // dome
        auto *w = new QWidget; auto *f = new QFormLayout(w);
        m_domeDepth = dsp(1500, 0, 20000, 50, QStringLiteral(" m"));
        m_domeAmp = dsp(300, 0, 5000, 20, QStringLiteral(" m"));
        m_domeCx = dsp(2000, -10000, 20000, 100, QStringLiteral(" m"));
        m_domeCy = dsp(2000, -10000, 20000, 100, QStringLiteral(" m"));
        m_domeR = dsp(1200, 100, 20000, 100, QStringLiteral(" m"));
        f->addRow(QStringLiteral("基准深度"), m_domeDepth);
        f->addRow(QStringLiteral("隆起幅度"), m_domeAmp);
        f->addRow(QStringLiteral("中心 X"), m_domeCx);
        f->addRow(QStringLiteral("中心 Y"), m_domeCy);
        f->addRow(QStringLiteral("半径"), m_domeR);
        m_genParams->addWidget(w);
    }
    { // syncline
        auto *w = new QWidget; auto *f = new QFormLayout(w);
        m_synDepth = dsp(1500, 0, 20000, 50, QStringLiteral(" m"));
        m_synAmp = dsp(300, 0, 5000, 20, QStringLiteral(" m"));
        m_synCx = dsp(2000, -10000, 20000, 100, QStringLiteral(" m"));
        m_synCy = dsp(2000, -10000, 20000, 100, QStringLiteral(" m"));
        m_synR = dsp(1200, 100, 20000, 100, QStringLiteral(" m"));
        f->addRow(QStringLiteral("基准深度"), m_synDepth);
        f->addRow(QStringLiteral("下凹幅度"), m_synAmp);
        f->addRow(QStringLiteral("中心 X"), m_synCx);
        f->addRow(QStringLiteral("中心 Y"), m_synCy);
        f->addRow(QStringLiteral("半径"), m_synR);
        m_genParams->addWidget(w);
    }
    { // wave
        auto *w = new QWidget; auto *f = new QFormLayout(w);
        m_waveDepth = dsp(1500, 0, 20000, 50, QStringLiteral(" m"));
        m_waveAmp = dsp(120, 0, 2000, 10, QStringLiteral(" m"));
        m_waveLen = dsp(2500, 200, 20000, 100, QStringLiteral(" m"));
        m_waveAz = dsp(30, 0, 360, 5, QStringLiteral(" °"));
        f->addRow(QStringLiteral("基准深度"), m_waveDepth);
        f->addRow(QStringLiteral("起伏幅度"), m_waveAmp);
        f->addRow(QStringLiteral("波长"), m_waveLen);
        f->addRow(QStringLiteral("波峰方位"), m_waveAz);
        m_genParams->addWidget(w);
    }
    vf->addWidget(m_genParams);
    auto *btnApply = new QPushButton(QStringLiteral("应用生成器到所选界面"));
    vf->addWidget(btnApply);
    root->addWidget(gbIf);

    // ---- 笔刷 ----
    auto *gbBrush = new QGroupBox(QStringLiteral("笔刷（在下方 2D 编辑图上拖绘）"));
    auto *fb = new QFormLayout(gbBrush);
    auto *sldR = new QSlider(Qt::Horizontal); sldR->setRange(50, 1500); sldR->setValue(250);
    auto *sldS = new QSlider(Qt::Horizontal); sldS->setRange(1, 100); sldS->setValue(20);
    fb->addRow(QStringLiteral("半径 (m)"), sldR);
    fb->addRow(QStringLiteral("强度 (m/次)"), sldS);
    root->addWidget(gbBrush);
    root->addStretch();

    // ---- 信号 ----
    connect(m_table, &QTableWidget::cellChanged, this, [this](int row, int col) {
        if (m_updating || row < 0 || row >= m_proj->layers.size()) return;
        auto &L = m_proj->layers[row];
        QTableWidgetItem *it = m_table->item(row, col);
        if (!it) return;
        bool ok = false;
        if (col == 0) L.name = it->text();
        else if (col == 1) { float v = it->text().toFloat(&ok); if (ok && v > 0) L.vp = v; }
        else if (col == 2) { float v = it->text().toFloat(&ok); if (ok && v > 0) L.rho = v; }
        emit m_proj->modelChanged();
    });
    connect(btnAdd, &QPushButton::clicked, this, [this] { m_proj->addLayer(); });
    connect(btnDel, &QPushButton::clicked, this, [this] {
        int row = m_table->currentRow();
        if (row >= 0) m_proj->removeLayer(row);
    });
    connect(m_ifCombo, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int i) { emit interfaceSelected(i); });
    connect(m_genKind, qOverload<int>(&QComboBox::currentIndexChanged), m_genParams,
            &QStackedWidget::setCurrentIndex);
    connect(btnApply, &QPushButton::clicked, this, [this] {
        int idx = m_ifCombo->currentIndex();
        if (idx >= 0) m_proj->applyGenerator(idx, collectParams());
    });
    auto emitBrush = [this, sldR, sldS] {
        emit brushParamsChanged(sldR->value(), sldS->value());
    };
    connect(sldR, &QSlider::valueChanged, this, emitBrush);
    connect(sldS, &QSlider::valueChanged, this, emitBrush);
}

SurfGenParams ModelPanel::collectParams() const {
    SurfGenParams p;
    p.kind = SurfGenKind(m_genKind->currentIndex());
    switch (p.kind) {
    case SurfGenKind::Flat: p.depth = m_flatDepth->value(); break;
    case SurfGenKind::Dip:
        p.depth = m_dipDepth->value(); p.dipDeg = m_dipDeg->value(); p.azimuthDeg = m_dipAz->value(); break;
    case SurfGenKind::Dome:
        p.depth = m_domeDepth->value(); p.amplitude = m_domeAmp->value();
        p.cx = m_domeCx->value(); p.cy = m_domeCy->value(); p.radius = m_domeR->value(); break;
    case SurfGenKind::Syncline:
        p.depth = m_synDepth->value(); p.amplitude = m_synAmp->value();
        p.cx = m_synCx->value(); p.cy = m_synCy->value(); p.radius = m_synR->value(); break;
    case SurfGenKind::Wave:
        p.depth = m_waveDepth->value(); p.amplitude = m_waveAmp->value();
        p.wavelength = m_waveLen->value(); p.azimuthDeg = m_waveAz->value(); break;
    }
    return p;
}

void ModelPanel::refresh() {
    if (m_updating) return;
    m_updating = true;
    refreshLayerTable();
    refreshInterfaceCombo();
    m_updating = false;
}

void ModelPanel::refreshLayerTable() {
    m_table->blockSignals(true);
    m_table->setRowCount(m_proj->layers.size());
    for (int i = 0; i < m_proj->layers.size(); ++i) {
        const auto &L = m_proj->layers[i];
        auto setItem = [&](int c, const QString &t) {
            auto *it = new QTableWidgetItem(t);
            m_table->setItem(i, c, it);
        };
        setItem(0, L.name);
        setItem(1, QString::number(L.vp));
        setItem(2, QString::number(L.rho));
        auto *btn = new QPushButton;
        btn->setStyleSheet(QStringLiteral("background:%1").arg(L.color.name()));
        btn->setFlat(true);
        connect(btn, &QPushButton::clicked, this, [this, i] {
            QColor c = QColorDialog::getColor(m_proj->layers[i].color, this);
            if (c.isValid()) {
                m_proj->layers[i].color = c;
                emit m_proj->modelChanged();
            }
        });
        m_table->setCellWidget(i, 3, btn);
    }
    m_table->blockSignals(false);
}

void ModelPanel::refreshInterfaceCombo() {
    int cur = m_ifCombo->currentIndex();
    m_ifCombo->blockSignals(true);
    m_ifCombo->clear();
    for (const auto &s : m_proj->interfaces) m_ifCombo->addItem(s.name);
    m_ifCombo->setCurrentIndex(std::min(cur, m_ifCombo->count() - 1));
    m_ifCombo->blockSignals(false);
    emit interfaceSelected(m_ifCombo->currentIndex());
}

} // namespace vsp
