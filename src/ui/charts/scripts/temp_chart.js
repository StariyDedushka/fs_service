let chart = null;
let controlRanges = { lower: 0, upper: 0 };

function makeConstantArray(length, value) {
    return Array(length).fill(value);
}

function initWebChannel() {
    console.log('initWebChannel called, qt defined: ' + (typeof qt !== 'undefined'));
    if (typeof QWebChannel === 'undefined') {
        console.log('QWebChannel not ready, retrying...');
        setTimeout(initWebChannel, 100);
        return;
    }

    new QWebChannel(qt.webChannelTransport, function(channel) {
        const dataBridge = channel.objects.dataBridge;
        if (!dataBridge) {
            console.error('dataBridge not found!');
            return;
        }

        let chartData = null;
        let rangesData = null;

        function tryCreateChart() {
            if (chartData && rangesData) {
                createChart(chartData, rangesData);
            }
        }

        dataBridge.getChartData(function(data) {
            console.log('Chart data received, points: ' + data.labels.length);
            chartData = data;
            tryCreateChart();
        });

        dataBridge.getControlRanges(function(ranges) {
            console.log('Ranges received: ' + JSON.stringify(ranges));
            rangesData = ranges;
            tryCreateChart();
        });

        dataBridge.dataUpdated.connect(function(data) {
            updateChart(data);
        });

        dataBridge.controlRangesUpdated.connect(function(ranges) {
            updateControlRanges(ranges);
        });
    });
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

    const ctx = canvas.getContext('2d');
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
            maintainAspectRatio: false,
            layout: {
                padding: { left: 10, right: 30, top: 10, bottom: 10 }
            },
            scales: {
                y: {
                    min: -5,
                    max: 30,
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
                    min: -5,
                    max: 30,
                    grid: { drawOnChartArea: false },
                    ticks: { display: false },
                    border: { display: true, color: '#bbbbbb', width: 2 }
                }
            }
        }
    });

    console.log('Chart created successfully');
}

function updateChart(data) {
    if (!chart) return;
    const length = data.labels.length;

    chart.data.labels = data.labels;
    chart.data.datasets[0].data = data.values;
    chart.data.datasets[1].data = makeConstantArray(length, controlRanges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, controlRanges.lower);

    chart.update();
}

function updateControlRanges(ranges) {
    controlRanges = ranges;
    if (!chart) return;

    const length = chart.data.labels.length;
    chart.data.datasets[1].data = makeConstantArray(length, ranges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, ranges.lower);

    chart.update();
}
