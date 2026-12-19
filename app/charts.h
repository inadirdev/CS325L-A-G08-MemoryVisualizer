#pragma once
#include "../module1-242754/pager.h"
#include "../module2-242715/tlb.h"
#include "../module3-242772/heap.h"
#include "session.h"
#include <QtWidgets>
inline const vector<int> courseTrace{7, 0, 1, 2, 0, 3, 0, 4, 2, 3,
                                     0, 3, 2, 1, 2, 0, 1, 7, 0, 1};
static const QColor inks[] = {"#60a5fa", "#42d6b4", "#ffb55e"};
struct Plot : QWidget {
  vector<vector<double>> data;
  QStringList labels;
  QString axis;
  Plot(QStringList l, QString x) : labels(l), axis(x) { setMinimumHeight(155); }
  void add(vector<double> values) {
    data.push_back(values);
    if (data.size() > 150)
      data.erase(data.begin());
    update();
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#101e31"));
    int w = width() - 80, h = height() - 86;
    double top = 1;
    for (auto &r : data)
      for (size_t i = 1; i < r.size(); i++)
        top = max(top, r[i]);
    for (int j = 0; j <= 4; j++) {
      int y = 40 + h * j / 4;
      p.setPen(QColor("#273b52"));
      p.drawLine(54, y, w + 54, y);
      p.setPen(QColor("#b8c9de"));
      p.drawText(4, y + 4, QString::number(top * (4 - j) / 4, 'f', 1));
    }
    p.drawText(0, height() - 24, width(), 22, Qt::AlignCenter, axis);
    if (!data.empty()) {
      p.drawText(52, height() - 26, QString::number(data.front()[0]));
      p.drawText(w + 38, height() - 26, QString::number(data.back()[0]));
    }
    for (int c = 0; c < labels.size(); c++) {
      p.setPen(QPen(inks[c], 2));
      p.drawText(55 + c * w / labels.size(), 23, labels[c]);
      QPolygonF line;
      for (auto &r : data) {
        double x = (r[0] - data.front()[0]) /
                   max(1., data.back()[0] - data.front()[0]);
        line << QPointF(54 + x * w, 40 + h * (1 - r[c + 1] / top));
      }
      p.drawPolyline(line);
      if (data.size() <= 32)
        for (auto point : line)
          p.drawEllipse(point, 2, 2);
    }
  }
  void save(QString path) {
    resize(940, 410);
    if (!grab().save(path + ".png"))
      throw runtime_error("PNG write failed");
    QFile f(path + ".csv");
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
      throw runtime_error("CSV write failed");
    QTextStream out(&f);
    out << axis << "," << labels.join(",") << "\n";
    for (auto &row : data) {
      for (size_t i = 0; i < row.size(); i++)
        out << (i ? "," : "") << row[i];
      out << "\n";
    }
  }
};
inline int graphs(string dir, volatile sig_atomic_t &cancel) {
  QDir().mkpath("graphs");
  Plot faults({"FIFO faults", "LRU faults"}, "Physical frames");
  for (int n = 1; n <= 8; n++) {
    Pager a{n, false}, b{n, true};
    for (int page : courseTrace) {
      Request r{Access, 1, page * 4096};
      a.run(r);
      b.run(r);
    }
    faults.add({double(n), double(a.state.faults), double(b.state.faults)});
  }
  faults.save("graphs/paging");
  Plot ratio({"Direct hit %", "Associative hit %"}, "TLB entries");
  for (int n : {2, 4, 8, 16, 32}) {
    Cache a{n, false}, b{n, true};
    for (int i = 0; i < 120; i++) {
      int page = (i % 6) * 4;
      Map m{{Access, 1, page * 4096}, page, 0};
      a.run(m);
      b.run(m);
    }
    ratio.add(
        {double(n), 100. * a.state.hits / 120, 100. * b.state.hits / 120});
  }
  ratio.save("graphs/tlb");
  Plot frag({"First-fit fragmentation %", "Best-fit fragmentation %"},
            "Heap operations");
  Heap a{false}, b{true};
  for (int k = 0; k < 6; k++) {
    a = Heap{false};
    b = Heap{true};
    for (int v : {380, 40, 190, 40, 100, -1, -3, 160, 85, -5, -6}) {
      Request x{v < 0 ? Release : Allocate, 1, abs(v)}, y = x;
      a.run(x);
      b.run(y);
      a.snapshot();
      b.snapshot();
      frag.add({double(frag.data.size() + 1), double(a.state.frag),
                double(b.state.frag)});
    }
  }
  frag.save("graphs/heap");
  Plot pressure({"Faults / 96 requests", "TLB hit %", "Fragmentation %"},
                "Stress processes");
  Session session(dir);
  for (int n = 1; n <= 8; n++) {
    if (!session.start() || !session.stress(n))
      return 2;
    for (int i = 0; i < 96; i++) {
      Request r;
      if (cancel || !session.nextStress(r) || !session.execute(r))
        return 3;
    }
    auto s = session.state;
    pressure.add({double(n), double(s[0].faults),
                  100. * s[1].hits / max(1, s[1].total), double(s[2].frag)});
    session.stop();
  }
  pressure.save("graphs/pressure");
  return 0;
}
