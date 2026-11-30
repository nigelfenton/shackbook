// Fetch the real NOAA figures with SolarClient, print them and what the
// Propagation window makes of them, and optionally save a picture of the
// window.
//
// Not a unit test — a bench tool. solar_client_test.cpp parses bodies that
// were copied into the test by hand; if NOAA changes a file's shape, that
// test goes on passing against the old shape. This asks the live service.
//
//   solar_live_probe [picture.png]
//
// Reads three public JSON files from services.swpc.noaa.gov and sends
// nothing but the request. Exit 0 when all three were read, 1 otherwise.

#include "PropagationPanel.h"
#include "SolarClient.h"

#include <QApplication>
#include <QTimer>

#include <cstdio>

using namespace ShackBook;

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const QString picture = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();

    SolarClient client;
    PropagationPanel panel;
    int rc = 1;

    QObject::connect(&client, &SolarClient::updated, &app,
                     [&](const SolarData& d, const QString& error) {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        std::printf("now          %s\n", qPrintable(now.toString(Qt::ISODate)));
        std::printf("solar flux   %.0f   at %s\n", d.sfi, qPrintable(d.sfiAt.toString(Qt::ISODate)));
        std::printf("Kp           %.2f  at %s\n", d.kp, qPrintable(d.kpAt.toString(Qt::ISODate)));
        std::printf("A (24 h)     %d\n", d.aIndex);
        std::printf("X-ray        %.3g W/m2 at %s\n", d.xrayWm2, qPrintable(d.xrayAt.toString(Qt::ISODate)));
        std::printf("fetch error  %s\n\n", error.isEmpty() ? "(none)" : qPrintable(error));

        panel.setData(d, now);
        panel.setFetchError(error);
        const Propagation::Outlook& o = panel.outlook();
        for (const QString& line : o.lines) std::printf("%s\n", qPrintable(line));
        std::printf("\n%-6s %-6s %s\n", "band", "day", "night");
        for (const auto& b : o.bands)
            std::printf("%-6s %-6s %s\n", qPrintable(b.band),
                        qPrintable(Propagation::ratingText(b.day)),
                        qPrintable(Propagation::ratingText(b.night)));

        if (!picture.isEmpty()) {
            panel.show();
            QApplication::processEvents();
            const bool saved = panel.grab().save(picture);
            std::printf("\npicture      %s %s\n", saved ? "saved to" : "NOT saved to",
                        qPrintable(picture));
        }
        rc = (error.isEmpty() && d.hasSfi() && d.hasKp() && d.hasXray()) ? 0 : 1;
        app.quit();
    });

    QTimer::singleShot(60000, &app, [&] {
        std::printf("no answer in 60 s\n");
        app.quit();
    });
    client.refresh();
    app.exec();
    return rc;
}
