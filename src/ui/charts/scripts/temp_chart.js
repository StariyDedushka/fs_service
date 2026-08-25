let chart = null;
// Nested by variable, matching DataBridge::getControlRanges()'s shape -- previously
// a flat {lower,upper} holding only the temperature range, so the chart never had
// anything to draw a humidity control-range band from.
let controlRanges = { temperature: { lower: 0, upper: 0 }, humidity: { lower: 0, upper: 0 } };

// si3k devices have no humidity control range at all (never emit one), so
// controlRanges.humidity stays at its untouched {0,0} default for them -- treated
// as "no band to draw" rather than a real 0..0 range, same way the humidity data
// series itself is hidden when every reading is 0 (see buildDatasets()/
// setVisibleVariables() below).
function hasHumidityRange(ranges) {
    return !!(ranges && ranges.humidity && (ranges.humidity.lower !== 0 || ranges.humidity.upper !== 0));
}

// Falls back to the same {0,0}/{0,0} shape controlRanges itself defaults to when
// getControlRanges() hasn't returned real data yet (or returns the old flat shape
// from a stale/mismatched build) -- keeps both call sites below in sync.
function normalizeRanges(ranges) {
    if (ranges && ranges.temperature && ranges.humidity) return ranges;
    return { temperature: { lower: 0, upper: 0 }, humidity: { lower: 0, upper: 0 } };
}
let dataBridgeGlobal = null;
let isCanvasReady = false;
let saveTimeout = null;
let canvasResizeTimer = null;
// Interactive chart's per-variable toggle state, driven by ChartsPage.qml's
// checkboxes via setVisibleVariables(). Internal series default visible (matches the
// chart's pre-existing always-on behavior); external default hidden (previously not
// even available).
let visibleVariables = { temperatureIn: true, temperatureOut: false, humidityIn: true, humidityOut: false };
// Most recent full dataset, kept so setVisibleVariables() can rebuild the chart's
// datasets without needing fresh data from C++.
let lastChartData = null;
// Set only in the hidden export view (ChartExportView.qml) — page.html is loaded
// there too, reusing this same script, but that instance's WebChannel registers a
// chartExportBridge object instead of dataBridge (see initWebChannel()).
let exportBridgeGlobal = null;

function makeConstantArray(length, value) {
    return Array(length).fill(value);
}

function createInspectionData(data) {
    if (!data.temperature || !data.temperature.length || !data.inspections || !data.inspections.length) {
        console.log('No temperature or inspection data');
        return [];
    }

    console.log('Raw inspections:', data.inspections);
    console.log('First 5 labels:', data.labels.slice(0, 5));

    const actualMinTemp = Math.min(...data.temperature);
    const actualMaxTemp = Math.max(...data.temperature);
    const actualTempRange = actualMaxTemp - actualMinTemp;
    const offset = actualTempRange * 0.05;

    console.log('Temperature range:', actualMinTemp, 'to', actualMaxTemp, 'range:', actualTempRange);
    console.log('Inspection offset:', offset);

    // Преобразуем labels обратно в timestamp'ы для сравнения
    const labelTimestamps = data.labels.map(label => {
        const parts = label.split(' ');
        const dateParts = parts[0].split('.');
        const timeParts = parts[1].split(':');

        const day = parseInt(dateParts[0]);
        const month = parseInt(dateParts[1]) - 1;
        const year = parseInt(dateParts[2]);
        const hours = parseInt(timeParts[0]);
        const minutes = parseInt(timeParts[1]);

        return Math.floor(new Date(year, month, day, hours, minutes, 0).getTime() / 1000);
    });

    // Создаем данные для инспекций
    const inspectionData = new Array(data.temperature.length).fill(null);

    // Обрабатываем пары инспекций [начало, конец]
    for (let i = 0; i < data.inspections.length; i += 2) {
        const startTimestamp = data.inspections[i];
        const endTimestamp = data.inspections[i + 1];

        if (endTimestamp === undefined) {
            console.warn('Odd number of inspection timestamps, skipping last one');
            break;
        }

        console.log(`Inspection pair: start=${startTimestamp}, end=${endTimestamp}`);

        // Находим все точки, попадающие в интервал инспекции
        for (let j = 0; j < labelTimestamps.length; j++) {
            if (labelTimestamps[j] >= startTimestamp && labelTimestamps[j] <= endTimestamp) {
                inspectionData[j] = data.temperature[j] - offset;
            }
        }
    }

    const inspectionCount = inspectionData.filter(v => v !== null).length;
    console.log(`Created ${inspectionCount} inspection points`);

    return inspectionData;
}

// Функция для поиска датасета по ключу
function findDataset(label) {
    if (!chart) return null;
    return chart.data.datasets.find(ds => ds.label === label);
}

// Функция для удаления датасета по ключу
function removeDataset(label) {
    if (!chart) return;
    const dataset = findDataset(label);
    if (dataset) {
        const index = chart.data.datasets.indexOf(dataset);
        if (index > -1) {
            chart.data.datasets.splice(index, 1);
        }
    }
}

// Функция для добавления или обновления датасета
function upsertDataset(config, data) {
    if (!chart) return;

    const existingDataset = findDataset(config.label);
    if (existingDataset) {
        // Обновляем существующий датасет
        existingDataset.data = data;
    } else {
        // Создаем новый датасет
        chart.data.datasets.push({
            ...config,
            data: data
        });
    }
}

function initWebChannel() {
    console.log('initWebChannel called, qt defined: ' + (typeof qt !== 'undefined'));
    if (typeof QWebChannel === 'undefined') {
        setTimeout(initWebChannel, 100);
        return;
    }

    new QWebChannel(qt.webChannelTransport, function(channel) {
        if (channel.objects.chartExportBridge) {
            initExportMode(channel.objects.chartExportBridge);
            return;
        }

        dataBridgeGlobal = channel.objects.dataBridge;

        if (!dataBridgeGlobal) {
            console.error('dataBridge not found!');
            return;
        }

        console.log('dataBridge obtained successfully');

        dataBridgeGlobal.dataUpdated.connect(function(data) {
            console.log('dataUpdated signal received');
            if (!chart) {
                dataBridgeGlobal.getControlRanges(function(ranges) {
                    const r = normalizeRanges(ranges);
                    dataBridgeGlobal.getValueRanges(function(valRanges) {
                        createChart(data, r, valRanges);
                    });
                });
            } else {
                updateChart(data);
                scheduleSave();
            }
        });

        dataBridgeGlobal.controlRangesUpdated.connect(function(ranges) {
            console.log('controlRangesUpdated signal received');
            updateControlRanges(ranges);
            scheduleSave();
        });

        dataBridgeGlobal.saveChartRequested.connect(function() {
            console.log('saveChartRequested signal received');
            saveChart();
        });

        if (dataBridgeGlobal.visibleVariablesChanged) {
            dataBridgeGlobal.visibleVariablesChanged.connect(function(vars) {
                setVisibleVariables(vars);
            });
        }

        dataBridgeGlobal.getChartData(function(data) {
            if (!data || !data.labels || data.labels.length === 0) {
                console.log('No chart data yet, waiting for dataUpdated signal');
                return;
            }
            dataBridgeGlobal.getControlRanges(function(ranges) {
                const r = normalizeRanges(ranges);
                dataBridgeGlobal.getValueRanges(function(valRanges) {
                    createChart(data, r, valRanges);
                });
            });
        });

        window.addEventListener('load', function() {
            console.log('Window fully loaded');
            updateCanvasSize();
        });

        // Debounced: a continuous window drag fires many ResizeObserver ticks in
        // quick succession, and reading getBoundingClientRect() immediately on each
        // one can catch the WebEngineView's viewport mid-reflow rather than at its
        // real final size (observed as needing a second resize before the chart
        // caught up). Only measuring once 200ms have passed with no further resize
        // gives layout time to fully settle first -- same debounce idiom the
        // time-range slider already uses (see rangeUpdateTimer in ChartsPage.qml).
        const observer = new ResizeObserver(() => {
            scheduleCanvasResize();
        });

        const canvas = document.getElementById('myChart');
        if (canvas) {
            observer.observe(canvas);
        }
    });
}

// --- Export mode: hidden ChartExportView.qml instance only ---------------------
// Produces the two fixed-range, single-series chart images the 102/212 PDF report
// embeds (temperature -40..70°C red, humidity 0..100% blue). Reuses the same Chart.js
// canvas/instance and html2canvas capture mechanism as the interactive chart above —
// just a different render/capture entry point, not a second chart engine.

function initExportMode(bridge) {
    exportBridgeGlobal = bridge;
    console.log('Chart export mode active');
    bridge.renderRequested.connect(function(variable, labels, values, rangeMin, rangeMax) {
        renderExportChart(variable, labels, values, rangeMin, rangeMax);
    });
}

function renderExportChart(variable, labels, values, rangeMin, rangeMax) {
    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found (export mode)');
        return;
    }

    const waitForSize = function(callback, attempts = 0) {
        const rect = canvas.getBoundingClientRect();
        if (rect.width > 0 && rect.height > 0) {
            canvas.width = rect.width;
            canvas.height = rect.height;
            callback();
        } else if (attempts < 20) {
            setTimeout(() => waitForSize(callback, attempts + 1), 100);
        } else {
            canvas.width = 800;
            canvas.height = 400;
            callback();
        }
    };

    waitForSize(function() {
        const ctx = canvas.getContext('2d');
        if (chart) {
            chart.destroy();
            chart = null;
        }

        const isTemperature = variable === 'temperature';
        const seriesConfig = {
            ...(isTemperature ? getTemperatureDatasetConfig() : getHumidityDatasetConfig()),
            // Sample report: fixed red temperature line, fixed blue humidity line —
            // distinct from the interactive combined chart's teal/blue palette, since
            // this is a single-purpose export rendering, not the live chart.
            borderColor: isTemperature ? 'rgb(224, 0, 0)' : 'rgb(0, 90, 224)',
            backgroundColor: 'transparent',
            fill: false,
            pointRadius: 0,
            yAxisID: 'y'
        };

        chart = new Chart(ctx, {
            type: 'line',
            data: {
                labels: labels,
                datasets: [{ ...seriesConfig, data: values }]
            },
            options: {
                responsive: false,
                animation: false,
                layout: { padding: { left: 10, right: 20, top: 10, bottom: 10 } },
                scales: {
                    y: {
                        min: rangeMin,
                        max: rangeMax,
                        title: { display: true, text: isTemperature ? 'T, °C' : 'Rh, %' }
                    },
                    x: { title: { display: false } }
                },
                plugins: { legend: { display: false } }
            }
        });

        // Chart.js paints synchronously with animation disabled, but a short delay
        // still lets the canvas fully settle before html2canvas reads its pixels.
        setTimeout(() => captureForExport(variable), 100);
    });
}

function captureForExport(variable) {
    const canvas = document.getElementById('myChart');
    if (!canvas || !exportBridgeGlobal) return;

    html2canvas(canvas, {
        scale: 2,
        backgroundColor: '#FFFFFF',
        logging: false
    })
        .then(function(renderedCanvas) {
            const imageData = renderedCanvas.toDataURL('image/png', 1.0);
            exportBridgeGlobal.deliverImage(variable, imageData);
        })
        .catch(function(err) {
            console.error('captureForExport html2canvas error:', err);
        });
}

function scheduleSave() {
    if (saveTimeout) {
        clearTimeout(saveTimeout);
    }
    saveTimeout = setTimeout(() => {
        updateCanvasSize();
        if (isCanvasReady) {
            saveChart();
        }
    }, 500);
}

function scheduleCanvasResize() {
    if (canvasResizeTimer) {
        clearTimeout(canvasResizeTimer);
    }
    canvasResizeTimer = setTimeout(() => {
        canvasResizeTimer = null;
        updateCanvasSize();
    }, 200);
}

function updateCanvasSize() {
    const canvas = document.getElementById('myChart');
    if (!canvas) return;

    const rect = canvas.getBoundingClientRect();
    if (rect.width > 0 && rect.height > 0) {
        if (canvas.width !== rect.width || canvas.height !== rect.height) {
            canvas.width = rect.width;
            canvas.height = rect.height;
            console.log('Canvas size updated:', canvas.width, 'x', canvas.height);
            if (chart) {
                // resize()'s own redraw goes through the chart's animation system
                // (animation.duration: 300, via requestAnimationFrame) -- but the
                // canvas.width/height write just above clears the canvas
                // immediately, synchronously. If another resize event lands within
                // that 300ms window (routine during an interactive drag), it clears
                // the canvas again before the previous animated redraw ever
                // finishes, leaving it blank. setVisibleVariables() (the checkbox
                // toggles) never hits this because it calls update({duration:0}) --
                // synchronous, no animation window to get interrupted in. Do the
                // same here instead of relying on resize()'s own animated redraw.
                chart.resize();
                chart.update({ duration: 0 });
                isCanvasReady = true;
            }
        }
    }
}

function buildDatasets(data, ranges, length, inspectionData) {
    const datasets = [];

    if (visibleVariables.temperatureIn) {
        datasets.push({ ...getTemperatureDatasetConfig(), data: data.temperature });
    }

    datasets.push({ ...getUpperBoundDatasetConfig(), data: makeConstantArray(length, ranges.temperature.upper) });
    datasets.push({ ...getLowerBoundDatasetConfig(), data: makeConstantArray(length, ranges.temperature.lower) });

    // Humidity control-range band -- si3k devices have no humidity control range at
    // all, so this stays absent for them (hasHumidityRange() is false), same as how
    // the humidity series itself is only added below when real data exists.
    if (hasHumidityRange(ranges)) {
        datasets.push({ ...getHumidityUpperBoundDatasetConfig(), data: makeConstantArray(length, ranges.humidity.upper) });
        datasets.push({ ...getHumidityLowerBoundDatasetConfig(), data: makeConstantArray(length, ranges.humidity.lower) });
    }

    // Добавляем инспекции если они есть
    if (inspectionData.length > 0 && inspectionData.some(v => v !== null)) {
        datasets.push({
            ...getInspectionDatasetConfig(),
            data: inspectionData
        });
        console.log('Inspection dataset added to chart');
    }

    // Добавляем влажность только если есть ненулевые данные
    if (visibleVariables.humidityIn && data.humidity && data.humidity.some(v => v > 0)) {
        datasets.push({ ...getHumidityDatasetConfig(), data: data.humidity });
    }

    if (visibleVariables.temperatureOut && data.temperatureOut) {
        datasets.push({ ...getTemperatureOutDatasetConfig(), data: data.temperatureOut });
    }

    if (visibleVariables.humidityOut && data.humidityOut) {
        datasets.push({ ...getHumidityOutDatasetConfig(), data: data.humidityOut });
    }

    return datasets;
}

// Applies a new visibility selection (from ChartsPage.qml's per-variable checkboxes)
// to the already-created interactive chart, without needing fresh data from C++.
function setVisibleVariables(vars) {
    if (!vars) return;
    visibleVariables = { ...visibleVariables, ...vars };
    if (!chart || !lastChartData) return;

    const data = lastChartData;

    if (visibleVariables.temperatureIn) {
        upsertDataset(getTemperatureDatasetConfig(), data.temperature);
    } else {
        removeDataset(DATASET_KEYS.TEMPERATURE);
    }

    if (visibleVariables.humidityIn && data.humidity && data.humidity.some(v => v > 0)) {
        upsertDataset(getHumidityDatasetConfig(), data.humidity);
    } else {
        removeDataset(DATASET_KEYS.HUMIDITY);
    }

    if (visibleVariables.temperatureOut && data.temperatureOut) {
        upsertDataset(getTemperatureOutDatasetConfig(), data.temperatureOut);
    } else {
        removeDataset(DATASET_KEYS.TEMPERATURE_OUT);
    }

    if (visibleVariables.humidityOut && data.humidityOut) {
        upsertDataset(getHumidityOutDatasetConfig(), data.humidityOut);
    } else {
        removeDataset(DATASET_KEYS.HUMIDITY_OUT);
    }

    chart.update({ duration: 0 });
}

function createChart(data, ranges, valRanges) {
    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found!');
        return;
    }

    controlRanges = ranges;
    lastChartData = data;
    const length = data.labels.length;
    const inspectionData = createInspectionData(data);

    const waitForSize = function(callback, attempts = 0) {
        const rect = canvas.getBoundingClientRect();
        if (rect.width > 0 && rect.height > 0) {
            canvas.width = rect.width;
            canvas.height = rect.height;
            console.log('Canvas dimensions set:', canvas.width, 'x', canvas.height);
            callback();
        } else if (attempts < 20) {
            console.log('Waiting for canvas size, attempt:', attempts + 1);
            setTimeout(() => waitForSize(callback, attempts + 1), 100);
        } else {
            canvas.width = 800;
            canvas.height = 400;
            console.log('Using fallback dimensions:', canvas.width, 'x', canvas.height);
            callback();
        }
    };

    waitForSize(function() {
        const ctx = canvas.getContext('2d');

        if (chart) {
            chart.destroy();
        }

        const datasets = buildDatasets(data, ranges, length, inspectionData);

        // Используем реальные мин/макс для оси Y
        const actualMinTemp = Math.min(...data.temperature);
        const actualMaxTemp = Math.max(...data.temperature);
        const actualTempRange = actualMaxTemp - actualMinTemp;
        const yMin = valRanges && valRanges.temperature ? valRanges.temperature.lower : actualMinTemp - actualTempRange * 0.1;
        const yMax = valRanges && valRanges.temperature ? valRanges.temperature.upper : actualMaxTemp + actualTempRange * 0.1;

        chart = new Chart(ctx, {
            type: 'line',
            data: {
                labels: data.labels,
                datasets: datasets
            },
            options: {
                // Deliberately not Chart.js's own responsive/aspect-ratio resize
                // handling -- it would install a second, independent resize path
                // on top of the manual ResizeObserver+updateCanvasSize() above
                // (needed here because Chart.js's internal resize listener isn't
                // reliable inside a QtWebEngine-embedded view -- see
                // docs/claude/chartjs-windows.md for the same category of
                // WebEngineView quirk). Two uncoordinated resize mechanisms fighting
                // over the same canvas is exactly what caused the chart to render
                // correctly only at specific sizes (whichever observer happened to
                // run last "won") and wrong at everything in between. Matches
                // renderExportChart()'s options below, which never had this bug.
                responsive: false,
                maintainAspectRatio: false,
                interaction: {
                    mode: 'index',
                    intersect: false
                },
                layout: {
                    padding: { left: 10, right: 30, top: 10, bottom: 20 }
                },
                scales: {
                    y: {
                        position: 'left',
                        min: yMin,
                        max: yMax,
                        border: { display: true, color: '#bbbbbb', width: 2 },
                        title: {
                            display: true,
                            text: 'Температура (°C)',
                            color: 'rgb(75, 192, 192)'
                        },
                        ticks: {
                            color: 'rgb(75, 192, 192)'
                        }
                    },
                    x: {
                        position: 'bottom',
                        border: { display: true, color: '#bbbbbb', width: 2 },
                        title: { display: true, text: 'Время' }
                    },
                    yRight: {
                        type: 'linear',
                        position: 'right',
                        min: valRanges ? valRanges.humidity.lower : 0,
                        max: valRanges ? valRanges.humidity.upper : 100,
                        grid: { drawOnChartArea: false },
                        border: { display: true, color: '#bbbbbb', width: 2 },
                        title: {
                            display: true,
                            text: 'Влажность (%)',
                            color: 'rgb(54, 162, 235)'
                        },
                        ticks: {
                            color: 'rgb(54, 162, 235)'
                        }
                    }
                },
                animation: {
                    duration: 300
                },
                plugins: {
                    tooltip: {
                        enabled: true
                    },
                    legend: {
                        position: 'top'
                    }
                }
            }
        });

        console.log('Chart created with ' + length + ' points');
        console.log('Y-axis range:', yMin, 'to', yMax);
        isCanvasReady = true;

        setTimeout(() => {
            saveChart();
        }, 500);
    });
}

function updateChart(data) {
    if (!chart) return;

    lastChartData = data;
    chart.data.labels = data.labels;

    // Обновляем основные датасеты используя централизованные ключи
    if (visibleVariables.temperatureIn) {
        upsertDataset(getTemperatureDatasetConfig(), data.temperature);
    }

    const upperBoundDataset = findDataset(DATASET_KEYS.UPPER_BOUND);
    if (upperBoundDataset) upperBoundDataset.data = makeConstantArray(data.labels.length, controlRanges.temperature.upper);

    const lowerBoundDataset = findDataset(DATASET_KEYS.LOWER_BOUND);
    if (lowerBoundDataset) lowerBoundDataset.data = makeConstantArray(data.labels.length, controlRanges.temperature.lower);

    // Humidity control-range band -- upsert/remove (not just update-if-present like
    // the temperature bounds above) since this one is genuinely conditional: a
    // device's humidity range may not have been read yet at chart-creation time, or
    // (si3k) may never arrive at all.
    if (hasHumidityRange(controlRanges)) {
        upsertDataset(getHumidityUpperBoundDatasetConfig(), makeConstantArray(data.labels.length, controlRanges.humidity.upper));
        upsertDataset(getHumidityLowerBoundDatasetConfig(), makeConstantArray(data.labels.length, controlRanges.humidity.lower));
    } else {
        removeDataset(DATASET_KEYS.HUMIDITY_UPPER_BOUND);
        removeDataset(DATASET_KEYS.HUMIDITY_LOWER_BOUND);
    }

    // Обновляем инспекции
    const inspectionData = createInspectionData(data);
    if (inspectionData.length > 0 && inspectionData.some(v => v !== null)) {
        upsertDataset(getInspectionDatasetConfig(), inspectionData);
    } else {
        removeDataset(DATASET_KEYS.INSPECTION);
    }

    // Обновляем влажность
    if (visibleVariables.humidityIn && data.humidity && data.humidity.some(v => v > 0)) {
        upsertDataset(getHumidityDatasetConfig(), data.humidity);
    }

    // Внешние датчики (только если включены соответствующей галочкой)
    if (visibleVariables.temperatureOut && data.temperatureOut) {
        upsertDataset(getTemperatureOutDatasetConfig(), data.temperatureOut);
    }
    if (visibleVariables.humidityOut && data.humidityOut) {
        upsertDataset(getHumidityOutDatasetConfig(), data.humidityOut);
    }

    // Обновляем диапазон оси Y
    const actualMinTemp = Math.min(...data.temperature);
    const actualMaxTemp = Math.max(...data.temperature);
    const actualTempRange = actualMaxTemp - actualMinTemp;
    chart.options.scales.y.min = actualMinTemp - actualTempRange * 0.1;
    chart.options.scales.y.max = actualMaxTemp + actualTempRange * 0.1;

    chart.update({ duration: 0 });
    console.log('Chart updated');
}

function updateControlRanges(ranges) {
    if (!ranges || !ranges.temperature) return;
    controlRanges = ranges;
    if (!chart) return;

    const length = chart.data.labels.length;
    const upperDataset = findDataset(DATASET_KEYS.UPPER_BOUND);
    const lowerDataset = findDataset(DATASET_KEYS.LOWER_BOUND);

    if (upperDataset) upperDataset.data = makeConstantArray(length, ranges.temperature.upper);
    if (lowerDataset) lowerDataset.data = makeConstantArray(length, ranges.temperature.lower);

    if (hasHumidityRange(ranges)) {
        upsertDataset(getHumidityUpperBoundDatasetConfig(), makeConstantArray(length, ranges.humidity.upper));
        upsertDataset(getHumidityLowerBoundDatasetConfig(), makeConstantArray(length, ranges.humidity.lower));
    } else {
        removeDataset(DATASET_KEYS.HUMIDITY_UPPER_BOUND);
        removeDataset(DATASET_KEYS.HUMIDITY_LOWER_BOUND);
    }

    chart.update({ duration: 0 });
}

function saveChart() {
    console.log('=== saveChart START ===');

    if (!dataBridgeGlobal) {
        console.error('dataBridgeGlobal is not initialized!');
        return;
    }

    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element not found!');
        return;
    }

    updateCanvasSize();

    html2canvas(canvas, {
        scale: 2,
        backgroundColor: '#FFFFFF',
        logging: false,
        useCORS: false,
        allowTaint: false
    })
        .then(function(renderedCanvas) {
            const imageData = renderedCanvas.toDataURL('image/png', 1.0);
            if (dataBridgeGlobal && typeof dataBridgeGlobal.saveChartImage === 'function') {
                dataBridgeGlobal.saveChartImage(imageData);
                console.log('saveChartImage called successfully');
            }
        })
        .catch(function(err) {
            console.error('html2canvas error:', err);
            try {
                const imageData = canvas.toDataURL('image/png', 1.0);
                if (dataBridgeGlobal && typeof dataBridgeGlobal.saveChartImage === 'function') {
                    dataBridgeGlobal.saveChartImage(imageData);
                }
            } catch (e) {
                console.error('Fallback save also failed:', e);
            }
        });
}

if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', initWebChannel);
} else {
    initWebChannel();
}

window.manualSaveImage = function() {
    console.log('Manual save triggered');
    saveChart();
};