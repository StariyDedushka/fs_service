let chart = null;

function initWebChannel() {
    console.log('Initializing QWebChannel...');

    if (typeof QWebChannel === 'undefined') {
        console.log('QWebChannel not ready, retrying...');
        setTimeout(initWebChannel, 100);
        return;
    }

    console.log('Creating QWebChannel...');

    new QWebChannel(qt.webChannelTransport, function(channel) {
        console.log('QWebChannel connected!');

        const dataBridge = channel.objects.dataBridge;

        if (!dataBridge) {
            console.error('dataBridge not found!');
            return;
        }

        console.log('Calling getChartData...');
        dataBridge.getChartData(function(data) {
            console.log('Data received:', data);
            createChart(data);
        });

        dataBridge.dataUpdated.connect(function(data) {
            updateChart(data);
        });
    });
}

if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', initWebChannel);
} else {
    initWebChannel();
}

function createChart(data) {
    console.log('Creating chart with data:', data);

    const canvas = document.getElementById('myChart');
    if (!canvas) {
        console.error('Canvas element "myChart" not found!');
        return;
    }

    const ctx = canvas.getContext('2d');
    chart = new Chart(ctx, {
        type: 'line',
        data: {
            labels: data.labels,
            datasets: [{
                label: 'Температура (°C)',
                data: data.values,
                borderColor: 'rgb(75, 192, 192)',
                backgroundColor: 'rgba(75, 192, 192, 0.2)',
                tension: 0.1,
                fill: true
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            layout: {
                padding: {
                    left: 10,
                    right: 30,
                    top: 10,
                    bottom: 10
                }
            },

            scales: {
                y: {
                    beginAtZero: false,
                    min: -5,
                    max: 25,
                    position: 'left',
                    border: {
                        display: true,
                        color: '#bbbbbb',
                        width: 2
                    },
                    title: {
                        display: true,
                        text: 'Температура (°C)'
                    }
                },
                x: {
                    position: 'bottom',
                    border: {
                        display: true,
                        color: '#bbbbbb',
                        width: 2
                    },
                    title: {
                        display: true,
                        text: 'Точка'
                    }
                },
                yRight: {
                    type: 'linear',
                    position: 'right',
                    display: true,
                    border: {
                        display: true,
                        color: '#bbbbbb',
                        width: 2
                    },
                    grid: {
                        drawOnChartArea: false
                    },
                    ticks: {
                        display: false
                    },
                    min: -5,
                    max: 25
                }
            }
        }
    });

    console.log('Chart created successfully');
}

function updateChart(data) {
    console.log('Updating chart with data:', data);

    if (chart) {
        chart.data.labels = data.labels;
        chart.data.datasets[0].data = data.values;
        chart.update();
        console.log('Chart updated');
    } else {
        console.log('Chart not created yet, creating new one');
        createChart(data);
    }
}
