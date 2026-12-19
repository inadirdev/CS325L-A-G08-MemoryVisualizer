#pragma once
#include "strip.h"

// The trace is a viewport. Keep the latest request in view even for long
// inputs.
struct TraceView : QWidget {
  QStringList refs;
  int current = -1;
  void load(QString input) {
    refs = input.split(QRegularExpression("[,\\s]+"), Qt::SkipEmptyParts);
    current = -1;
    update();
  }
  TraceView() { setFixedHeight(42); }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#b7cbe5"));
    p.drawText(
        0, 0, 154, height(), Qt::AlignVCenter,
        QString("Reference   %1 / %2").arg(current + 1).arg(refs.size()));
    int cell = 38;
    for (auto &s : refs)
      cell = max(cell, p.fontMetrics().horizontalAdvance(s) + 16);
    int count = max(1, (width() - 158) / cell);
    int first = clamp(current - count / 2, 0, max(0, int(refs.size()) - count));
    for (int j = first; j < min(first + count, int(refs.size())); j++) {
      QRect r(154 + cell * (j - first), 5, cell - 5, 32);
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(j == current  ? "#87bcff"
                        : j < current ? "#1b3757"
                                      : "#132237"));
      p.drawRoundedRect(r, 6, 6);
      p.setPen(QColor(j == current  ? "#07172d"
                      : j < current ? "#d0e5ff"
                                    : "#91a8c3"));
      p.drawText(r, Qt::AlignCenter, refs[j]);
    }
  }
};
struct Metric : QWidget {
  int role;
  QString value, caption;
  QVector<double> series;
  Metric(int i) : role(i) {
    setMinimumHeight(92);
    setMaximumHeight(104);
  }
  void showValue(QString v, QString c, double point = -1) {
    value = v;
    caption = c;
    if (point < 0)
      series.clear();
    else {
      series.push_back(point);
      if (series.size() > 40)
        series.removeFirst();
    }
    update();
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#253953"));
    p.setBrush(QColor("#132337"));
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 11, 11);
    p.setPen(inks[role]);
    auto font = p.font();
    font.setBold(true);
    font.setPixelSize(12);
    p.setFont(font);
    p.drawText(15, 22,
               QStringList{"PAGE FAULTS", "TLB HIT RATIO",
                           "HEAP FRAGMENTATION"}[role]);
    font.setPixelSize(26);
    p.setFont(font);
    p.setPen(QColor("#f4f8fe"));
    p.drawText(14, 54, value);
    font.setPixelSize(13);
    font.setBold(false);
    p.setFont(font);
    p.setPen(QColor("#c1d2e5"));
    p.drawText(15, 78, caption);
    if (series.size() < 2)
      return;
    double top =
        role == 0 ? max(1., *max_element(series.begin(), series.end())) : 100.;
    QPolygonF line;
    int span = width() / 3;
    for (int i = 0; i < series.size(); i++)
      line << QPointF(width() - 18 - span +
                          i * span / double(series.size() - 1),
                      55 - 34 * series[i] / top);
    p.setPen(QPen(inks[role], 2));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(line);
    p.setBrush(inks[role]);
    p.drawEllipse(line.last(), 2.5, 2.5);
  }
};
struct Results : QWidget {
  QComboBox *choice = new QComboBox;
  Plot *plot = new Plot({}, "");
  QLabel *note = new QLabel;
  Results() {
    auto layout = new QVBoxLayout(this);
    choice->addItems(
        {"Paging   /   FIFO vs LRU", "TLB   /   Direct vs associative",
         "Heap   /   First fit vs best fit", "Pressure   /   1–8 processes"});
    layout->addWidget(choice);
    layout->addWidget(plot, 1);
    layout->addWidget(note);
    connect(choice, &QComboBox::currentIndexChanged, this,
            [this] { reload(); });
    reload();
  }
  void reload() {
    QString path = "graphs/" +
                   QStringList{"paging", "tlb", "heap",
                               "pressure"}[choice->currentIndex()] +
                   ".csv";
    QFile file(path);
    plot->data.clear();
    plot->labels.clear();
    plot->axis.clear();
    plot->update();
    note->setText(
        "No results yet. Click Export graphs to run the four experiments.");
    if (!file.open(QIODevice::ReadOnly))
      return;
    auto header = QString::fromUtf8(file.readLine()).trimmed().split(',');
    if (header.size() < 2 || header.size() > 4)
      return;
    plot->axis = header.takeFirst();
    plot->labels = header;
    while (!file.atEnd()) {
      auto fields = file.readLine().trimmed().split(',');
      if (fields.size() != header.size() + 1)
        continue;
      vector<double> row;
      for (auto field : fields) {
        bool ok;
        double x = field.toDouble(&ok);
        if (!ok || !isfinite(x))
          break;
        row.push_back(x);
      }
      if (row.size() == size_t(fields.size()))
        plot->add(row);
    }
    if (plot->data.size())
      note->setText(path + "    •    Fixed workload    •    Export graphs "
                           "reruns all experiments and resets the simulation.");
  }
};
