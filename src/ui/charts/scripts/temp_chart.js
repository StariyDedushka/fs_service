let chart = null;
let controlRanges = { lower: 0, upper: 0 };
let dataBridgeGlobal = null;
let isCanvasReady = false;
let saveTimeout = null;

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
                    const r = (ranges && ranges.lower !== undefined)
                        ? ranges
                        : { lower: 0, upper: 0 };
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

        dataBridgeGlobal.getChartData(function(data) {
            if (!data || !data.labels || data.labels.length === 0) {
                console.log('No chart data yet, waiting for dataUpdated signal');
                return;
            }
            dataBridgeGlobal.getControlRanges(function(ranges) {
                const r = (ranges && ranges.lower !== undefined)
                    ? ranges
                    : { lower: 0, upper: 0 };
                dataBridgeGlobal.getValueRanges(function(valRanges) {
                    createChart(data, r, valRanges);
                });
            });
        });

        window.addEventListener('load', function() {
            console.log('Window fully loaded');
            updateCanvasSize();
        });

        const observer = new ResizeObserver(() => {
            updateCanvasSize();
        });

        const canvas = document.getElementById('myChart');
        if (canvas) {
            observer.observe(canvas);
        }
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
                chart.resize();
                isCanvasReady = true;
            }
        }
    }
}

function buildDatasets(data, ranges, length, inspectionData) {
    const datasets = [
        {
            ...getTemperatureDatasetConfig(),
            data: data.temperature
        },
        {
            ...getUpperBoundDatasetConfig(),
            data: makeConstantArray(length, ranges.upper)
        },
        {
            ...getLowerBoundDatasetConfig(),
            data: makeConstantArray(length, ranges.lower)
        }
    ];

    // Добавляем инспекции если они есть
    if (inspectionData.length > 0 && inspectionData.some(v => v !== null)) {
        datasets.push({
            ...getInspectionDatasetConfig(),
            data: inspectionData
        });
        console.log('Inspection dataset added to chart');
    }

    // Добавляем влажность только если есть ненулевые данные
    if (data.humidity && data.humidity.some(v => v > 0)) {
        datasets.push({
            ...getHumidityDatasetConfig(),
            data: data.humidity
        });
    }

    return datasets;
}

function createChart(data, ranges, valRanges) {
    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found!');
        return;
    }

    controlRanges = ranges;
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
                responsive: true,
                maintainAspectRatio: true,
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

    chart.data.labels = data.labels;

    // Обновляем основные датасеты используя централизованные ключи
    const tempDataset = findDataset(DATASET_KEYS.TEMPERATURE);
    if (tempDataset) tempDataset.data = data.temperature;

    const upperBoundDataset = findDataset(DATASET_KEYS.UPPER_BOUND);
    if (upperBoundDataset) upperBoundDataset.data = makeConstantArray(data.labels.length, controlRanges.upper);

    const lowerBoundDataset = findDataset(DATASET_KEYS.LOWER_BOUND);
    if (lowerBoundDataset) lowerBoundDataset.data = makeConstantArray(data.labels.length, controlRanges.lower);

    // Обновляем инспекции
    const inspectionData = createInspectionData(data);
    if (inspectionData.length > 0 && inspectionData.some(v => v !== null)) {
        upsertDataset(getInspectionDatasetConfig(), inspectionData);
    } else {
        removeDataset(DATASET_KEYS.INSPECTION);
    }

    // Обновляем влажность
    if (data.humidity && data.humidity.some(v => v > 0)) {
        upsertDataset(getHumidityDatasetConfig(), data.humidity);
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
    if (!ranges || ranges.lower === undefined) return;
    controlRanges = ranges;
    if (!chart) return;

    const length = chart.data.labels.length;
    const upperDataset = findDataset(DATASET_KEYS.UPPER_BOUND);
    const lowerDataset = findDataset(DATASET_KEYS.LOWER_BOUND);

    if (upperDataset) upperDataset.data = makeConstantArray(length, ranges.upper);
    if (lowerDataset) lowerDataset.data = makeConstantArray(length, ranges.lower);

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