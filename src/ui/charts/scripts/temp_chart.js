let chart = null;
let controlRanges = { lower: 0, upper: 0 };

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
        const dataBridge = channel.objects.dataBridge;
        if (!dataBridge) {
            console.error('dataBridge not found!');
            return;
        }

        dataBridge.dataUpdated.connect(function(data) {
            if (!chart) {
                // График ещё не создан — пробуем создать с актуальными данными
                dataBridge.getControlRanges(function(ranges) {
                    const r = (ranges && ranges.lower !== undefined)
                        ? ranges
                        : { lower: 0, upper: 0 };
                    createChart(data, r);
                });
            } else {
                updateChart(data);
            }
        });

        dataBridge.controlRangesUpdated.connect(function(ranges) {
            updateControlRanges(ranges);
        });
<<<<<<< HEAD
<<<<<<< HEAD
=======
       dataBridge.saveChartRequested.connect(saveAsPdf);
>>>>>>> dev1
=======
       dataBridge.saveChartRequested.connect(saveAsPdf);
>>>>>>> dev1

        // Пробуем загрузить данные, которые уже есть (если страница открыта после чтения)
        dataBridge.getChartData(function(data) {
            if (!data || !data.labels || data.labels.length === 0) {
                console.log('No chart data yet, waiting for dataUpdated signal');
                return;
            }
            dataBridge.getControlRanges(function(ranges) {
                const r = (ranges && ranges.lower !== undefined)
                    ? ranges
                    : { lower: 0, upper: 0 };
                createChart(data, r);
            });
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

    console.log('Chart created, points: ' + length);
}

function updateChart(data) {
    if (!chart) return;
    const length = data.labels.length;

    chart.data.labels = data.labels;
    chart.data.datasets[0].data = data.values;
    chart.data.datasets[1].data = makeConstantArray(length, controlRanges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, controlRanges.lower);

    chart.update();
    saveAsPdf();
}

function updateControlRanges(ranges) {
    if (!ranges || ranges.lower === undefined) return;
    controlRanges = ranges;
    if (!chart) return;

    const length = chart.data.labels.length;
    chart.data.datasets[1].data = makeConstantArray(length, ranges.upper);
    chart.data.datasets[2].data = makeConstantArray(length, ranges.lower);

    chart.update();
}

var saveAsPdf = () => {
    console.log('saveAsPdf called');
<<<<<<< HEAD

    html2canvas(document.getElementById("myChart"))
        .then(function(renderedCanvas) {
            console.log('html2canvas done');
            const { jsPDF } = window.jspdf;  // вот это
=======
    const dpi = 150;
    html2canvas(document.getElementById("myChart"), { scale: dpi / 96 })
        .then(function(renderedCanvas) {
            console.log('html2canvas done');
            const { jsPDF } = window.jspdf;
>>>>>>> dev1
            var img = renderedCanvas.toDataURL('image/png');
            var doc = new jsPDF();
            doc.addImage(img, 'PNG', 10, 10, 190, 110);
            doc.save('test.pdf');
            console.log('PDF saved');
        })
        .catch(function(err) {
            console.error('html2canvas error: ' + err);
        });
}