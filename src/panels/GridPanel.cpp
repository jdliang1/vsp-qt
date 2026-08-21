#include "GridPanel.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include "core/SegyWriter.h"

namespace vsp {

GridPanel::GridPanel(Project *proj, QWidget *parent) : QWidget(parent), m_proj(proj) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    auto *gb = new QGroupBox(QStringLiteral("网格化参数"));
    auto *f = new QFormLayout(gb);
    m_nx = new QSpinBox; m_nx->setRange(10, 2000); m_nx->setValue(201);
    m_ny = new QSpinBox; m_ny->setRange(10, 2000); m_ny->setValue(201);
    m_nz = new QSpinBox; m_nz->setRange(10, 10000); m_nz->setValue(640);
    m_dz = new QDoubleSpinBox; m_dz->setRange(0.5, 500); m_dz->setValue(5);
    m_dz->setSuffix(QStringLiteral(" m"));
    f->addRow(QStringLiteral("NX（inline）"), m_nx);
    f->addRow(QStringLiteral("NY（crossline）"), m_ny);
    f->addRow(QStringLiteral("NZ（垂向）"), m_nz);
    f->addRow(QStringLiteral("垂向采样 dz"), m_dz);
    auto *note = new QLabel(QStringLiteral("dx/dy 由模型范围与 NX/NY 决定"));
    note->setStyleSheet("color:#8a919e");
    f->addRow(note);
    root->addWidget(gb);

    auto *btnGen = new QPushButton(QStringLiteral("⚙ 生成速度体"));
    m_exportBtn = new QPushButton(QStringLiteral("💾 导出速度体 SEG-Y"));
    m_exportBtn->setEnabled(false);
    m_info = new QLabel(QStringLiteral("尚未生成"));
    m_info->setWordWrap(true);
    m_info->setStyleSheet("color:#aab0bc");
    root->addWidget(btnGen);
    root->addWidget(m_exportBtn);
    root->addWidget(m_info);
    root->addStretch();

    connect(btnGen, &QPushButton::clicked, this, [this] {
        qint64 cells = qint64(m_nx->value()) * m_ny->value() * m_nz->value();
        if (cells > 200000000LL) {
            QMessageBox::warning(this, QStringLiteral("网格过大"),
                                 QStringLiteral("网格超过 2 亿样点（约 800 MB），请减小 NX/NY/NZ。"));
            return;
        }
        m_vol = sampleVelocityGrid(*m_proj, m_nx->value(), m_ny->value(),
                                   m_nz->value(), m_dz->value());
        m_hasVol = true;
        m_exportBtn->setEnabled(true);
        m_info->setText(QStringLiteral("速度体 %1×%2×%3 = %4 M 样点（%5 MB）\n"
                                       "dx=%6 m  dy=%7 m  dz=%8 m\n速度范围 %9 ~ %10 m/s")
                            .arg(m_vol.nx).arg(m_vol.ny).arg(m_vol.nz)
                            .arg(cells / 1e6, 0, 'f', 1)
                            .arg(cells * 4 / 1048576.0, 0, 'f', 1)
                            .arg(m_vol.dx, 0, 'f', 1).arg(m_vol.dy, 0, 'f', 1)
                            .arg(m_vol.dz, 0, 'f', 1)
                            .arg(m_vol.vmin, 0, 'f', 0).arg(m_vol.vmax, 0, 'f', 0));
        emit statusMessage(QStringLiteral("速度体已生成"));
    });

    connect(m_exportBtn, &QPushButton::clicked, this, [this] {
        if (!m_hasVol) return;
        QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出速度体 SEG-Y"), QStringLiteral("velocity_model.sgy"),
            QStringLiteral("SEG-Y (*.sgy *.segy)"));
        if (path.isEmpty()) return;
        QString err;
        if (SegyWriter::writeVolume(path, m_vol.data.constData(), m_vol.nx, m_vol.ny, m_vol.nz,
                                    m_vol.dx, m_vol.dy, m_vol.dz, m_vol.x0, m_vol.y0, &err))
            emit statusMessage(QStringLiteral("已导出 %1").arg(path));
        else
            QMessageBox::warning(this, QStringLiteral("导出失败"), err);
    });
}

} // namespace vsp
