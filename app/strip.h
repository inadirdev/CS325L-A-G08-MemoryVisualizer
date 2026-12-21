#pragma once
#include "charts.h"
struct Strip : QWidget {
  int role;
  Snapshot info{};
  explicit Strip(int i) : role(i) {
    setMinimumHeight(64);
    setMaximumHeight(80);
  }
  bool event(QEvent *ev) override {
    if (ev->type() == QEvent::ToolTip && width() > 0) {
      auto h = static_cast<QHelpEvent *>(ev);
      int x = h->pos().x();
      for (int j = 0; j < info.count; j++) {
        QString text;
        if (role == 2) {
          auto b = info.blocks[j];
          int pos = x * 1024 / width();
          if (pos < b.start || pos >= b.start + b.size)
            continue;
          text =
              QString("%1 • %2 KiB • starts at %3 KiB")
                  .arg(b.id ? QString("Block #%1 • PID %2").arg(b.id).arg(b.pid)
                            : "Free")
                  .arg(b.size)
                  .arg(b.start);
        } else {
          if (x * info.count / width() != j)
            continue;
          auto e = info.entries[j];
          text = QString("%1 %2").arg(role ? "Slot" : "Frame").arg(j);
          text += e.pid < 0 ? " • empty"
                            : QString(" • PID %1 • page %2 • frame %3")
                                  .arg(e.pid)
                                  .arg(e.page)
                                  .arg(e.frame);
        }
        QToolTip::showText(h->globalPos(), text, this);
        return true;
      }
    }
    return QWidget::event(ev);
  }
  void set(const Snapshot &value) {
    info = value;
    update();
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#a7bdd5"));
    p.drawText(0, 15,
               role == 0   ? "RESIDENT PAGES"
               : role == 1 ? "TLB SLOTS   /   VIRTUAL PAGES"
                           : "HEAP   /   1,024 KiB");
    int n = info.count;
    for (int i = 0; i < n; i++) {
      int left = i * width() / n,
          right = (i + 1) * width() / n;
      bool filled = false;
      QString label;
      if (role == 2) {
        Block b = info.blocks[i];
        left = b.start * width() / 1024;
        right = (b.start + b.size) * width() / 1024;
        filled = b.id;
        label = filled ? QString("#%1").arg(b.id) : "Free";
      } else {
        Entry e = info.entries[i];
        filled = e.pid >= 0;
        label = filled ? QString::number(e.page) : "–";
      }
      QRect r(left, 23, max(1, right - left - 3), height() - 26);
      p.setPen(role != 2 && filled && i == info.frame
                   ? QPen(QColor("#ffffff"), 2)
                   : QPen(Qt::NoPen));
      p.setBrush(filled ? inks[role] : QColor("#22344c"));
      p.drawRoundedRect(r, 5, 5);
      p.setPen(filled ? QColor("#081524") : QColor("#c1d4e7"));
      if (p.fontMetrics().horizontalAdvance(label) + 4 < r.width())
        p.drawText(r, Qt::AlignCenter, label);
    }
  }
};
