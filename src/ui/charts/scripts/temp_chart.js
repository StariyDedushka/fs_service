let chart = null;
let controlRanges = { lower: 0, upper: 0 };
let dataBridgeGlobal = null;
let isPageVisible = false;
let isCanvasReady = false;
let saveTimeout = null;

function makeConstantArray(length, value) {
    return Array(length).fill(value);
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

        document.addEventListener('visibilitychange', function() {
            isPageVisible = !document.hidden;
            console.log('Page visibility changed:', isPageVisible);
            if (isPageVisible && chart) {
                updateCanvasSize();
            }
        });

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
            }
        });

        dataBridgeGlobal.controlRangesUpdated.connect(function(ranges) {
            console.log('controlRangesUpdated signal received');
            updateControlRanges(ranges);
        });

        dataBridgeGlobal.saveChartRequested.connect(function() {
            console.log('saveChartRequested signal received');
            forceSaveChart();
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
            isPageVisible = true;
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

function getInspectionPoint() {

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

function createChart(data, ranges, valRanges) {
    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found!');
        return;
    }

    controlRanges = ranges;
    const length = data.labels.length;

    // Создаем данные для инспекций на основе температуры, смещенные вниз на 5%
    const inspectionData = [];
    const tempRange = Math.max(...data.temperature) - Math.min(...data.temperature);
    const offset = tempRange * 0.05; // 5% от диапазона температур

    if (data.inspections && data.inspections.length > 0) {
        for (let i = 0; i < data.labels.length; i++) {
            // Проверяем, есть ли инспекция для этой временной метки
            if (data.inspections.includes(data.labels[i])) {
                // Смещаем значение температуры вниз на 5%
                inspectionData.push(data.temperature[i] - offset);
            } else {
                inspectionData.push(null); // null для точек без инспекций
            }
        }
    }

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

        const datasets = [
            {
                label: 'Температура (°C)',
                data: data.temperature,
                yAxisID: 'y',
                borderColor: 'rgb(75, 192, 192)',
                backgroundColor: 'rgba(75, 192, 192, 0.2)',
                tension: 0.1,
                fill: true,
                pointRadius: 2,
                order: 1
            },
            {
                label: 'Верхняя граница',
                data: makeConstantArray(length, ranges.upper),
                borderColor: 'rgba(255, 99, 132, 0.8)',
                borderWidth: 2,
                borderDash: [6, 4],
                backgroundColor: 'transparent',
                pointRadius: 0,
                fill: false,
                order: 0,
                yAxisID: 'y'
            },
            {
                label: 'Нижняя граница',
                data: makeConstantArray(length, ranges.lower),
                borderColor: 'rgba(255, 159, 64, 0.8)',
                borderWidth: 2,
                borderDash: [6, 4],
                backgroundColor: 'transparent',
                pointRadius: 0,
                fill: false,
                order: 0,
                yAxisID: 'y'
            }
        ];

        // Добавляем инспекции если они есть
        if (inspectionData.length > 0) {
            datasets.push({
                label: 'Инспекция',
                data: inspectionData,
                yAxisID: 'y',
                borderColor: 'rgb(255, 0, 0)',
                backgroundColor: 'rgb(255, 0, 0)',
                pointRadius: 6,
                pointStyle: 'triangle',
                showLine: false, // Только точки, без соединительных линий
                order: 2,
                fill: false
            });
        }

        // Добавляем влажность только если есть ненулевые данные
        if (data.humidity && data.humidity.some(v => v > 0)) {
            datasets.push({
                label: 'Влажность (%)',
                data: data.humidity,
                yAxisID: 'yRight',
                borderColor: 'rgb(54, 162, 235)',
                backgroundColor: 'rgba(54, 162, 235, 0.2)',
                tension: 0.1,
                fill: true,
                pointRadius: 2,
                order: 2
            });
        }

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
                    padding: { left: 10, right: 30, top: 10, bottom: 10 }
                },
                scales: {
                    y: {
                        position: 'left',
                        min: valRanges ? valRanges.temperature.lower : undefined,
                        max: valRanges ? valRanges.temperature.upper : undefined,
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

        console.log('Chart created, points: ' + length);
        isCanvasReady = true;

        setTimeout(() => {
            if (isPageVisible) {
                saveChart();
            }
        }, 500);
    });
}

function updateChart(data) {
    if (!chart) return;

    chart.data.labels = data.labels;
    chart.data.datasets[0].data = data.temperature;
    chart.data.datasets[1].data = makeConstantArray(data.labels.length, controlRanges.upper);
    chart.data.datasets[2].data = makeConstantArray(data.labels.length, controlRanges.lower);

    // Обновляем инспекции
    const inspectionDataset = chart.data.datasets.find(ds => ds.label === 'Инспекция');
    if (data.inspections && data.inspections.length > 0) {
        const tempRange = Math.max(...data.temperature) - Math.min(...data.temperature);
        const offset = tempRange * 0.05;

        const inspectionData = data.temperature.map((temp, index) => {
            if (data.inspections.includes(data.labels[index])) {
                return temp - offset;
            }
            return null;
        });

        if (inspectionDataset) {
            inspectionDataset.data = inspectionData;
        } else {
            chart.data.datasets.push({
                label: 'Инспекция',
                data: inspectionData,
                yAxisID: 'y',
                borderColor: 'rgb(255, 0, 0)',
                backgroundColor: 'rgb(255, 0, 0)',
                pointRadius: 6,
                pointStyle: 'triangle',
                showLine: false,
                order: 2,
                fill: false
            });
        }
    } else if (inspectionDataset) {
        // Удаляем датасет инспекций если их больше нет
        const index = chart.data.datasets.indexOf(inspectionDataset);
        if (index > -1) {
            chart.data.datasets.splice(index, 1);
        }
    }

    // Обновляем или добавляем влажность
    if (data.humidity && data.humidity.some(v => v > 0)) {
        const humidityDataset = chart.data.datasets.find(ds => ds.label === 'Влажность (%)');
        if (humidityDataset) {
            humidityDataset.data = data.humidity;
        } else {
            chart.data.datasets.push({
                label: 'Влажность (%)',
                data: data.humidity,
                yAxisID: 'yRight',
                borderColor: 'rgb(54, 162, 235)',
                backgroundColor: 'rgba(54, 162, 235, 0.2)',
                tension: 0.1,
                fill: true,
                pointRadius: 2,
                order: 2
            });
        }
    }

    chart.update({ duration: 0 });

    console.log('Data updated, auto-saving...');
    if (saveTimeout) {
        clearTimeout(saveTimeout);
    }
    saveTimeout = setTimeout(() => {
        updateCanvasSize();
        if (isPageVisible && isCanvasReady) {
            saveChart();
        }
    }, 500);
}

function updateControlRanges(ranges) {
    if (!ranges || ranges.lower === undefined) return;
    controlRanges = ranges;
    if (!chart) return;

    const length = chart.data.labels.length;
    chart.data.datasets[1].data = makeConstantArray(length, ranges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, ranges.lower);

    chart.update({ duration: 0 });
}

// function waitForPageAndSave(attempts = 0) {
//     const maxAttempts = 50;

//     console.log('Waiting for page and canvas, attempt:', attempts + 1);

//     if (!isPageVisible) {
//         console.log('Page not visible yet, waiting...');
//         setTimeout(() => waitForPageAndSave(attempts + 1), 100);
//         return;
//     }

//     updateCanvasSize();

//     const canvas = document.getElementById('myChart');
//     if (!canvas || canvas.width === 0 || canvas.height === 0 || canvas.offsetParent === null) {
//         console.log('Canvas not ready, waiting...');
//         if (attempts < maxAttempts) {
//             setTimeout(() => waitForPageAndSave(attempts + 1), 100);
//         } else {
//             console.error('Timeout waiting for canvas, forcing save');
//             forceSaveChart();
//         }
//         return;
//     }

//     if (!chart) {
//         console.log('Chart not created yet, waiting...');
//         if (attempts < maxAttempts) {
//             setTimeout(() => waitForPageAndSave(attempts + 1), 100);
//         }
//         return;
//     }

//     console.log('Page and canvas ready, proceeding with save');
//     setTimeout(() => {
//         saveChart();
//     }, 200);
// }

function forceSaveChart() {
    console.log('=== forceSaveChart START ===');
    updateCanvasSize();

    setTimeout(() => {
        saveChart();
    }, 300);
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

    const rect = canvas.getBoundingClientRect();
    console.log('Canvas display size:', rect.width, 'x', rect.height);
    console.log('Canvas buffer size:', canvas.width, 'x', canvas.height);

    html2canvas(canvas, {
        scale: 2,
        backgroundColor: '#FFFFFF',
        logging: false,
        useCORS: false,
        allowTaint: false
    })
        .then(function(renderedCanvas) {
            console.log('html2canvas result size:', renderedCanvas.width, 'x', renderedCanvas.height);

            const imageData = renderedCanvas.toDataURL('image/png', 1.0);
            console.log('Image data length:', imageData.length);

            if (dataBridgeGlobal && typeof dataBridgeGlobal.saveChartImage === 'function') {
                dataBridgeGlobal.saveChartImage(imageData);
                console.log('saveChartImage called successfully');
            }
        })
        .catch(function(err) {
            console.error('html2canvas error:', err);
            const imageData = canvas.toDataURL('image/png', 1.0);
            if (dataBridgeGlobal && typeof dataBridgeGlobal.saveChartImage === 'function') {
                dataBridgeGlobal.saveChartImage(imageData);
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
    forceSaveChart();
};