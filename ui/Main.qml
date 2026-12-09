import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1100
    height: 700
    visible: true
    title: "AeroTest — Avionics Simulation & Verification Dashboard (Educational)"

    header: TabBar {
        id: tabBar
        TabButton { text: "Aircraft Overview" }
        TabButton { text: "Bus Monitor" }
        TabButton { text: "Test Executive" }
        TabButton { text: "Fault Manager" }
        TabButton { text: "Requirements" }
        TabButton { text: "Test Reports" }
    }

    StackLayout {
        anchors.fill: parent
        anchors.margins: 16
        currentIndex: tabBar.currentIndex

        ColumnLayout {
            Label { text: "Aircraft Overview — 5 Synthetic Subsystems"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Engine, Fuel, Navigation, Flight Control, Landing Gear (+ Air Data)" }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Label { text: "Bus Monitor — CAN & MIL-STD-1553 Traffic"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Attach BusMonitor / Mil1553Monitor to inspect live frames and decoded words." }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Label { text: "Test Executive — YAML Scenarios"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Load and execute YAML scenarios from scenarios/ with pass/fail status." }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Label { text: "Fault Manager — Drop / Corrupt / Delay / Error / Parity"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Arm reversible fault specs and inspect diagnostic outcomes." }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Label { text: "Requirements Traceability"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Tracks verified, failed, and unverified requirements from docs/requirements/traceability_matrix.csv." }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Label { text: "Test Reports — JSON / JUnit / Markdown / SQLite History"; font.bold: true; font.pixelSize: 18 }
            Label { text: "Inspect persisted runs from ResultsStore and export reports." }
            Item { Layout.fillHeight: true }
        }
    }
}
