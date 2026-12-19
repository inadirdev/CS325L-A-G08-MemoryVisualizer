#include "dashboard.h"
static volatile sig_atomic_t quitting = 0;
static void interrupt(int) { quitting = 1; }
struct Window : QWidget {
  Session s;
  QTimer timer, watchdog;
  vector<QSocketNotifier *> notify;
  QTabWidget *tabs = new QTabWidget;
  Metric *stats[3];
  TraceView *timeline = new TraceView;
  Results *results = new Results;
  QLabel *load = new QLabel;
  QLabel *badge[3];
  QLabel *status = new QLabel("Ready"), *detail[3], *worker = new QLabel;
  QComboBox *alg[3];
  QSpinBox *frames, *entries, *speed, *address, *amount, *block, *processes;
  QLineEdit *trace;
  Plot *plots[3];
  Strip *bars[3], *mini[3];
  QTableWidget *table[3];
  QPlainTextEdit *log = new QPlainTextEdit;
  QPushButton *play, *pauseStress;
  vector<int> pages;
  size_t cursor = 0;
  int mask = 0;
  bool pressure = false, paused = false;
  QProcess experiment;
  QElapsedTimer last;
  explicit Window(string path) : s(path) {
    setWindowTitle("G8   /   Memory Visualizer");
    resize(1160, 760);
    setStyleSheet(R"(
   QWidget{background:#0c1523;color:#e8eef8;font:14px 'DejaVu Sans'}
   QLabel#hero{font:bold 25px 'DejaVu Sans'}
   QToolTip{background:#183455;color:#ffffff;padding:6px} QLabel#stat{font:bold 18px 'DejaVu Sans';padding:15px;background:#172840;border-radius:8px}
   QTabWidget::pane{border:1px solid #263e59}
   QTabBar::tab{padding:11px 18px;background:#142034;color:#adbed3}
   QTabBar::tab:selected{color:#66dfc8;border-bottom:3px solid #4ac6b1}
   QPushButton,QComboBox,QLineEdit,QSpinBox,QHeaderView::section{padding:7px;background:#192e47;border:1px solid #304560;border-radius:5px}
   QPushButton:hover{background:#285587} QPushButton#primary{background:#1e63c9}
   QPlainTextEdit,QTableWidget{background:#101e31;border:0;gridline-color:#283c55}
   QPlainTextEdit{font:13px monospace;color:#b2cce6}
  )");
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(10);
    auto row = [&](QVBoxLayout *box) {
      auto r = new QHBoxLayout;
      box->addLayout(r);
      return r;
    };
    auto line = row(root);
    auto title = new QLabel("Memory Visualizer    /    G8");
    title->setObjectName("hero");
    line->addWidget(title);

    status->setMinimumWidth(110);
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    status->setAlignment(Qt::AlignVCenter | Qt::AlignRight);
    line->addWidget(status, 5);
    auto btn = [&](QHBoxLayout *r, QString text, auto action) {
      auto b = new QPushButton(text);
      r->addWidget(b);
      connect(b, &QPushButton::clicked, this, action);
      return b;
    };
    auto spin = [](QHBoxLayout *r, QString label, int low, int high,
                   int value) {
      r->addWidget(new QLabel(label));
      auto b = new QSpinBox;
      b->setRange(low, high);
      b->setValue(value);
      r->addWidget(b);
      return b;
    };
    btn(line, "Export graphs", [this] { exportPlots(); });
    btn(line, "Reset", [this] { reset(); });
    btn(line, "Stop", [this] { halt("Stopped • press Reset to reconnect"); });
    auto cards = row(root);
    for (int i = 0; i < 3; i++) {
      stats[i] = new Metric(i);
      cards->addWidget(stats[i], 1);
    }
    root->addWidget(timeline);
    root->addWidget(tabs, 1);
    auto tab = [&](QString name) {
      auto w = new QWidget;
      tabs->addTab(w, name);
      return new QVBoxLayout(w);
    };
    auto overview = tab("Overview");
    auto preview = row(overview);
    for (int i = 0; i < 3; i++) {
      mini[i] = new Strip(i);
      preview->addWidget(mini[i], 1);
    }
    for (int i = 0; i < 3; i++) {
      detail[i] = new QLabel;
      detail[i]->setStyleSheet("color:" + inks[i].name() + ";padding:5px");
      overview->addWidget(detail[i]);
    }
    overview->addWidget(
        new QLabel("EVENT LOG    /    Heap → Pager → TLB → Heap"));
    log->setReadOnly(true);
    log->setMaximumBlockCount(200);
    overview->addWidget(log, 1);
    QStringList names = {"Paging && replacement", "TLB && translation",
                         "Heap allocator"};
    QStringList options[3] = {{"FIFO", "LRU"},
                              {"Direct mapped", "Fully associative"},
                              {"First fit", "Best fit"}};
    QStringList headers[3] = {{"Frame", "PID", "Page", "Stamp"},
                              {"Slot", "PID", "Page", "Frame"},
                              {"Start KiB", "Size KiB", "Block ID", "Owner"}};
    QStringList metrics = {"Cumulative page faults", "TLB hit ratio %",
                           "External fragmentation %"};
    for (int i = 0; i < 3; i++) {
      auto box = tab(names[i]);
      auto r = row(box);
      alg[i] = new QComboBox;
      alg[i]->addItems(options[i]);
      r->addWidget(alg[i]);
      if (i == 0) {
        frames = spin(r, "Frames", 1, 8, 3);
        btn(r, "Step", [this] {
          if (!pressure) {
            if (!pages.empty() && cursor == pages.size() && !mask)
              reset();
            timer.stop();
            play->setText("Resume");
            next();
          }
        });
      } else if (i == 1) {
        entries = spin(r, "Entries", 2, 32, 4);
        address = spin(r, "Virtual address", 0, INT_MAX, 8197);
        btn(r, "Translate", [this] { issue({Access, 1, address->value()}); });
        btn(r, "Flush TLB", [this] { issue({Flush}); });
      } else {
        amount = spin(r, "KiB", 1, 4096, 128);
        btn(r, "Malloc", [this] { issue({Allocate, 1, amount->value()}); });
        block = spin(r, "ID", 1, 999999, 1);
        btn(r, "Free", [this] { issue({Release, 1, block->value()}); });
        btn(r, "Compact", [this] { issue({Compact}); });
      }
      r->addStretch();
      badge[i] = new QLabel;
      badge[i]->setMinimumWidth(80);
      badge[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
      r->addWidget(badge[i], 4);
      bars[i] = new Strip(i);
      box->addWidget(bars[i]);
      table[i] = new QTableWidget(0, 4);
      table[i]->setHorizontalHeaderLabels(headers[i]);
      table[i]->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
      table[i]->verticalHeader()->hide();
      table[i]->setEditTriggers(QAbstractItemView::NoEditTriggers);
      box->addWidget(table[i], 1);
      plots[i] = new Plot({metrics[i]}, "Recent events");
      box->addWidget(plots[i], 1);
    }
    tabs->addTab(results, "Experiments");
    auto r = row(root);
    r->addWidget(new QLabel("Pages"));
    trace = new QLineEdit("7 0 1 2 0 3 0 4 2 3 0 3 2 1 2 0 1 7 0 1");
    r->addWidget(trace, 1);
    speed = spin(r, "Delay (ms)", 50, 3000, 350);
    play = btn(r, "Start", [this] {
      if (pressure)
        return;
      if (!pages.empty() && cursor == pages.size() && !mask)
        reset();
      if (timer.isActive()) {
        timer.stop();
        play->setText("Resume");
      } else {
        timer.start(speed->value());
        play->setText("Pause");
        next();
      }
    });
    play->setObjectName("primary");
    r = row(root);
    processes = spin(r, "Memory pressure   /   processes", 1, 8, 4);
    auto slide = new QSlider(Qt::Horizontal);
    slide->setRange(1, 8);
    slide->setValue(4);
    r->addWidget(slide);
    connect(slide, &QSlider::valueChanged, processes, &QSpinBox::setValue);
    connect(processes, &QSpinBox::valueChanged, slide, &QSlider::setValue);
    btn(r, "Start load", [this] {
      reset();
      if (s.cmd < 0)
        return;
      if (!s.stress(processes->value())) {
        halt("Stress start failed");
        return;
      }
      pressure = true;
      timer.start(speed->value());
      next();
    });
    pauseStress = btn(r, "Pause load", [this] {
      if (!pressure)
        return;
      paused = !paused;
      s.pause(paused);
      pauseStress->setText(paused ? "Resume load" : "Pause load");
      if (paused)
        timer.stop();
      else
        timer.start(speed->value());
      status->setText(paused ? "Load paused" : "Running");
    });
    btn(r, "Stop load", [this] {
      if (pressure) {
        timer.stop();
        s.endStress();
        pressure = paused = false;
        pauseStress->setText("Pause load");
        status->setText("Load stopped");
      }
    });
    auto foot = row(root);
    foot->addWidget(worker);
    foot->addStretch();
    foot->addWidget(load);
    worker->setStyleSheet("color:#86dfc8;font-size:12px");
    load->setStyleSheet("color:#ffcd86;font-size:12px");
    connect(&watchdog, &QTimer::timeout, this, [this, slide] {
      QStringList ids;
      for (auto pid : s.group)
        ids << QString::number(pid);
      QString msg = ids.empty() ? "Load idle"
                                : QString("%1 %2   •   PID %3")
                                      .arg(ids.size())
                                      .arg(paused ? "paused" : "active")
                                      .arg(ids.join(", "));
      load->setText(msg);
      load->setToolTip(msg);
      slide->setEnabled(!pressure);
      processes->setEnabled(!pressure);
      pauseStress->setEnabled(pressure);
      play->setEnabled(!pressure && s.cmd >= 0);
    });
    connect(&timer, &QTimer::timeout, this, [this] { next(); });
    connect(speed, &QSpinBox::valueChanged, &timer,
            [this](int ms) { timer.setInterval(ms); });
    connect(&watchdog, &QTimer::timeout, this, [this] {
      if (quitting)
        close();
      else if (mask && last.elapsed() > 4000)
        halt("Worker timeout • Reset");
    });
    watchdog.start(100);
    connect(&experiment, &QProcess::finished, this,
            [this](int rc, QProcess::ExitStatus) {
              reset();
              results->reload();
              if (!rc)
                tabs->setCurrentWidget(results);
              status->setText(rc ? "Export failed"
                                 : "Saved CSV + PNG in graphs/");
            });
    for (auto a : alg)
      connect(a, &QComboBox::currentIndexChanged, this, [this] { reset(); });
    for (auto b : {frames, entries})
      connect(b, &QSpinBox::valueChanged, this, [this] { reset(); });
    connect(trace, &QLineEdit::textEdited, this, [this] {
      if (mask || pressure || cursor || timer.isActive() || s.state[0].total)
        reset();
      else {
        pages.clear();
        timeline->load(trace->text());
      }
    });
    reset();
  }
  void exportPlots() {
    if (experiment.state() != QProcess::NotRunning)
      return;
    halt("Running experiments…");
    experiment.start(QCoreApplication::applicationFilePath(), {"--graphs"});
  }
  void halt(QString msg) {
    timer.stop();
    mask = 0;
    pressure = paused = false;
    for (auto n : notify) {
      n->setEnabled(false);
      n->deleteLater();
    }
    notify.clear();
    s.stop();
    status->setText(msg);
    worker->setText("Workers offline");
    play->setText("Start");
    pauseStress->setText("Pause load");
  }
  ~Window() {
    if (experiment.state() != QProcess::NotRunning)
      experiment.waitForFinished(15000);
    halt("Closed");
  }
  void reset() {
    if (experiment.state() != QProcess::NotRunning)
      return;
    halt("Ready");
    cursor = 0;
    pages.clear();
    log->clear();
    timeline->load(trace->text());
    for (int i = 0; i < 3; i++) {
      plots[i]->data.clear();
      plots[i]->update();
      table[i]->setRowCount(0);
      detail[i]->clear();
      badge[i]->clear();
      Snapshot empty;
      empty.count = i == 0 ? frames->value() : i == 1 ? entries->value() : 1;
      if (i == 2)
        empty.blocks[0] = {0, 1024, 0, 0};
      bars[i]->set(empty);
      mini[i]->set(empty);
    }
    stats[0]->showValue("0", "Awaiting first reference");
    stats[1]->showValue("—", "No address translations");
    stats[2]->showValue("0%", "1,024 KiB free");
    if (!s.start({frames->value(), entries->value(), alg[0]->currentIndex(),
                  alg[1]->currentIndex(), alg[2]->currentIndex()})) {
      halt("Startup failed • check workers and /tmp/memviz_*");
      return;
    }
    worker->setText(QString("●  Connected     Pager %1     TLB %2     Heap %3")
                        .arg(s.workers[0])
                        .arg(s.workers[1])
                        .arg(s.workers[2]));
    for (int i = 0; i < 3; i++) {
      auto n = new QSocketNotifier(s.out[i], QSocketNotifier::Read, this);
      notify.push_back(n);
      connect(n, &QSocketNotifier::activated, this,
              [this, i] { updatePanel(i); });
    }
  }
  void issue(Request r) {
    if (mask || s.cmd < 0)
      return;
    mask = r.op == Flush ? 2 : r.op == Compact ? 4 : 7;
    last.restart();
    if (!s.submit(r))
      halt("Worker stopped");
  }
  void next() {
    if (mask || s.cmd < 0)
      return;
    if (pressure) {
      Request r;
      if (!s.nextStress(r))
        halt("Stress worker failed");
      else
        issue(r);
      return;
    }
    if (pages.empty()) {
      for (auto x : trace->text().split(QRegularExpression("[,\\s]+"),
                                        Qt::SkipEmptyParts)) {
        bool ok;
        int v = x.toInt(&ok);
        if (!ok || v < 0 || v > INT_MAX / 4096) {
          pages.clear();
          break;
        }
        pages.push_back(v);
      }
      if (pages.empty()) {
        timer.stop();
        play->setText("Start");
        status->setText("Invalid page list");
        return;
      }
    }
    if (cursor == pages.size()) {
      timer.stop();
      play->setText("Start");
      status->setText("Complete • Start to replay");
      return;
    }
    timeline->current = int(cursor);
    timeline->update();
    issue({Access, 1, pages[cursor++] * 4096});
  }
  void updatePanel(int i) {
    if (!s.take(i)) {
      halt("Worker stopped • input closed");
      return;
    }
    Snapshot &v = s.state[i];
    mask &= ~(1 << i);
    if (i == 2 && !v.cycles)
      mask = 0;
    QString message = QString::fromUtf8(v.message);
    bool hit = message.contains("HIT"),
         miss = message.contains("MISS") || message.contains("FAULT") ||
                message.contains("failed") || message.contains("Unknown");
    QString tone = hit ? "#68e3ba" : miss ? "#ffa49b" : inks[i].name();
    QString module = QStringList{"Pager", "TLB", "Heap"}[i];
    if (i == 0 && v.frame >= 0 && v.frame < bars[i]->info.count) {
      auto old = bars[i]->info.entries[v.frame];
      if (miss && old.pid >= 0)
        message +=
            QString("   •   evicted P%1 page %2").arg(old.pid).arg(old.page);
    }
    badge[i]->setText(message);
    badge[i]->setToolTip(message);
    badge[i]->setStyleSheet("font-size:12px;color:" + tone);
    detail[i]->setText(module + "     " + message);
    detail[i]->setStyleSheet("padding:2px;color:" + tone);
    auto time = QTime::currentTime().toString("HH:mm:ss.zzz");
    log->appendHtml(QString("<span style='color:#94acc8'>%1 &nbsp; %2 &nbsp; "
                            "</span><span style='color:%3'>%4</span>")
                        .arg(time, module, tone, message.toHtmlEscaped()));
    if (!mask)
      status->setText(
          paused     ? "Load paused"
          : pressure ? QString("Pressure • %1 processes").arg(s.group.size())
                     : message);
    double metric = 0;
    if (i == 0) {
      metric = v.faults;
      int hits = v.total - v.faults;
      stats[i]->showValue(
          QString::number(v.faults),
          QString("%1 hits   •   %2% hit   /   %3% fault")
              .arg(hits)
              .arg(100. * hits / max(1, v.total), 0, 'f', 1)
              .arg(100. * v.faults / max(1, v.total), 0, 'f', 1),
          metric);
    } else if (i == 1) {
      metric = 100. * v.hits / max(1, v.total);
      stats[i]->showValue(
          v.total ? QString("%1%").arg(metric, 0, 'f', 1) : "—",
          QString("%1 of %2 hits   •   %3 cycles avg")
              .arg(v.hits)
              .arg(v.total)
              .arg(double(v.elapsed) / max(1, v.total), 0, 'f', 1),
          metric);
    } else {
      metric = v.frag;
      stats[i]->showValue(QString("%1%").arg(v.frag),
                          QString("%1 KiB used   /   %2 KiB free")
                              .arg(v.used)
                              .arg(1024 - v.used),
                          metric);
    }
    plots[i]->add(
        {plots[i]->data.empty() ? 1. : plots[i]->data.back()[0] + 1, metric});
    bars[i]->set(v);
    mini[i]->set(v);
    table[i]->setRowCount(v.count);
    for (int j = 0; j < v.count; j++) {
      QStringList fields;
      if (i == 2) {
        Block b = v.blocks[j];
        fields << QString::number(b.start) << QString::number(b.size)
               << (b.id ? QString::number(b.id) : "Free")
               << (b.pid ? QString::number(b.pid) : "—");
      } else {
        Entry e = v.entries[j];
        fields << QString::number(j);
        for (int x : {e.pid, e.page, i ? e.frame : e.age})
          fields << (e.pid < 0 ? "—" : QString::number(x));
      }
      for (int k = 0; k < 4; k++) {
        auto item = new QTableWidgetItem(fields[k]);
        if ((i == 2 && !v.blocks[j].id) || (i != 2 && v.frame == j)) {
          item->setForeground(QBrush(QColor(tone)));
          if (i != 2 && v.entries[j].pid >= 0)
            item->setBackground(QBrush(QColor(miss ? "#452530" : "#113b3b")));
        }
        table[i]->setItem(j, k, item);
      }
    }
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  string dir = QCoreApplication::applicationDirPath().toStdString();

  signal(SIGINT, interrupt);
  signal(SIGTERM, interrupt);
  if (argc > 1 && string(argv[1]) == "--graphs")
    return graphs(dir, quitting);
  Window w(dir);
  w.show();
  if (argc > 1 && string(argv[1]) == "--load-test") {
    if (w.s.cmd < 0 || !w.s.stress(4))
      return 3;
    w.pressure = true;
    w.timer.start(80);
  }
  if (argc > 1 && string(argv[1]) == "--smoke") {
    w.speed->setValue(50);
    w.play->click();
    QTimer::singleShot(2600, &w, [&] {
      bool pass =
          w.s.state[0].faults == 15 && w.s.state[1].total == 20 && w.mask == 0;
      w.grab().save("graphs/overview.png");
      w.tabs->setCurrentIndex(1);
      w.grab().save("graphs/paging-view.png");
      if (!pass) {
        app.exit(1);
        return;
      }
      w.tabs->setCurrentWidget(w.results);
      w.results->choice->setCurrentIndex(3);
      w.grab().save("graphs/experiments-view.png");
      w.reset();
      w.tabs->setCurrentIndex(3);
      w.issue({Allocate, 1, 128});
      QTimer::singleShot(300, &w, [&] {
        if (w.mask || w.s.state[2].used != 128) {
          app.exit(2);
          return;
        }
        w.issue({Compact});
        QTimer::singleShot(300, &w, [&] {
          if (w.mask) {
            app.exit(3);
            return;
          }
          w.tabs->setCurrentIndex(2);
          w.issue({Flush});
          QTimer::singleShot(300, &w, [&] {
            app.exit(w.mask || w.s.state[1].entries[0].pid != -1 ? 4 : 0);
          });
        });
      });
    });
  }
  return app.exec();
}
