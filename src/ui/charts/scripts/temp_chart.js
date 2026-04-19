let chart = null;
let controlRanges = { lower: 0, upper: 0 };
let dataBridgeGlobal = null;
let isPageVisible = false;
let isCanvasReady = false;
let saveTimeout = null;
let isFirstRender = true;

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

        // Отслеживаем видимость страницы
        document.addEventListener('visibilitychange', function() {
            isPageVisible = !document.hidden;
            console.log('Page visibility changed:', isPageVisible);
            if (isPageVisible && chart) {
                updateCanvasSize();
            }
        });

        // Подключаем сигналы
        dataBridgeGlobal.dataUpdated.connect(function(data) {
            console.log('dataUpdated signal received');
            if (!chart) {
                dataBridgeGlobal.getControlRanges(function(ranges) {
                    const r = (ranges && ranges.lower !== undefined)
                        ? ranges
                        : { lower: 0, upper: 0 };
                    createChart(data, r);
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
                createChart(data, r);
            });
        });

        window.addEventListener('load', function() {
            console.log('Window fully loaded');
            isPageVisible = true;
            updateCanvasSize();
        });

        // Также ждем появления canvas
        const observer = new ResizeObserver(() => {
            updateCanvasSize();
        });

        const canvas = document.getElementById('myChart');
        if (canvas) {
            observer.observe(canvas);
        }
    });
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

function checkCanvasReady() {
    const canvas = document.getElementById('myChart');
    if (canvas && canvas.width > 0 && canvas.height > 0 && canvas.offsetParent !== null) {
        console.log('Canvas is ready, size:', canvas.width, 'x', canvas.height);
        isCanvasReady = true;
        return true;
    } else {
        console.log('Canvas not ready yet, waiting...');
        isCanvasReady = false;
        return false;
    }
}

function waitForPageAndSave(attempts = 0) {
    const maxAttempts = 50;

    console.log('Waiting for page and canvas, attempt:', attempts + 1);

    if (!isPageVisible) {
        console.log('Page not visible yet, waiting...');
        setTimeout(() => waitForPageAndSave(attempts + 1), 100);
        return;
    }

    updateCanvasSize();

    const canvas = document.getElementById('myChart');
    if (!canvas || canvas.width === 0 || canvas.height === 0 || canvas.offsetParent === null) {
        console.log('Canvas not ready, waiting...');
        if (attempts < maxAttempts) {
            setTimeout(() => waitForPageAndSave(attempts + 1), 100);
        } else {
            console.error('Timeout waiting for canvas, forcing save');
            forceSaveChart();
        }
        return;
    }

    if (!chart) {
        console.log('Chart not created yet, waiting...');
        if (attempts < maxAttempts) {
            setTimeout(() => waitForPageAndSave(attempts + 1), 100);
        }
        return;
    }

    console.log('Page and canvas ready, proceeding with save');
    setTimeout(() => {
        saveChart();
    }, 200);
}

function forceSaveChart() {
    console.log('=== forceSaveChart START ===');
    updateCanvasSize();

    setTimeout(() => {
        saveChart();
    }, 300);
}

if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', initWebChannel);
} else {
    initWebChannel();
}

function createChart(data, ranges) {
    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found!');
        return;
    }

    controlRanges = ranges;
    const length = data.labels.length;

    // Ждем реальных размеров canvas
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
            // Fallback размеры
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

        chart = new Chart(ctx, {
            type: 'line',
            data: {
                labels: data.labels,
                datasets: [
                    {
                        label: 'Температура (°C)',
                        data: data.values,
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
                        order: 0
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
                        order: 0
                    }
                ]
            },
            options: {
                responsive: true,
                maintainAspectRatio: true,
                layout: {
                    padding: { left: 10, right: 30, top: 10, bottom: 10 }
                },
                scales: {
                    y: {
                        // min: -5,
                        // max: 30,
                        position: 'left',
                        border: { display: true, color: '#bbbbbb', width: 2 },
                        title: { display: true, text: 'Температура (°C)' }
                    },
                    x: {
                        position: 'bottom',
                        border: { display: true, color: '#bbbbbb', width: 2 },
                        title: { display: true, text: 'Точка' }
                    },
                    yRight: {
                        type: 'linear',
                        position: 'right',
                        // min: -5,
                        // max: 30,
                        grid: { drawOnChartArea: false },
                        ticks: { display: false },
                        border: { display: true, color: '#bbbbbb', width: 2 }
                    }
                },
                animation: {
                    duration: 300
                },
                plugins: {
                    tooltip: {
                        enabled: true
                    }
                }
            }
        });

        console.log('Chart created, points: ' + length);
        isCanvasReady = true;

        // Сохраняем после создания
        setTimeout(() => {
            if (isPageVisible) {
                saveChart();
            }
        }, 500);
    });
}

function updateChart(data) {
    if (!chart) return;
    const length = data.labels.length;

    chart.data.labels = data.labels;
    chart.data.datasets[0].data = data.values;
    chart.data.datasets[1].data = makeConstantArray(length, controlRanges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, controlRanges.lower);

    chart.update({ duration: 0 });

    console.log('Data updated, auto-saving...');
    if (saveTimeout) {
        clearTimeout(saveTimeout);
    }
    saveTimeout = setTimeout(() => {
        updateCanvasSize();
        if (isPageVisible && isCanvasReady) {
            saveChart();
        } else {
            waitForPageAndSave();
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

    // Получаем актуальные размеры canvas
    const rect = canvas.getBoundingClientRect();
    console.log('Canvas display size:', rect.width, 'x', rect.height);
    console.log('Canvas buffer size:', canvas.width, 'x', canvas.height);

    // Используем оригинальный canvas с его реальными размерами
    // НЕ создаем временный canvas, НЕ меняем размеры

    // Просто используем html2canvas с коэффициентом 2 для лучшего качества
    const scale = 2; // Увеличиваем в 2 раза для ретина-экранов

    html2canvas(canvas, {
        scale: scale,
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
            // Fallback: прямой экспорт
            const imageData = canvas.toDataURL('image/png', 1.0);
            if (dataBridgeGlobal && typeof dataBridgeGlobal.saveChartImage === 'function') {
                dataBridgeGlobal.saveChartImage(imageData);
            }
        });
}

window.manualSaveImage = function() {
    console.log('Manual save triggered');
    forceSaveChart();
};