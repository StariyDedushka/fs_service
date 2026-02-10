console.log("Chart.js script loaded");
console.log("Chart object available:", typeof Chart);

document.addEventListener('DOMContentLoaded', function() {
    console.log("DOM loaded");

    const canvas = document.getElementById('temp_humidity');
    console.log("Canvas found:", canvas);

    if (!canvas) {
        console.error("Canvas element not found!");
        return;
    }

    try {
        const ctx = canvas.getContext('2d');
        console.log("Canvas context:", ctx);

        const chart = new Chart(ctx, {
            type: 'line',
            data: {
                labels: ['2010', '2011', '2012', '2013', '2014', '2015', '2016'],
                datasets: [{
                    label: 'Temperature',
                    data: [10, 20, 15, 25, 22, 30, 28],
                    backgroundColor: 'rgba(75, 192, 192, 0.6)',
                    borderColor: 'rgba(75, 192, 192, 1)',
                    borderWidth: 1
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                scales: {
                    y: {
                        beginAtZero: true
                    }
                }
            }
        });

        console.log("Chart created:", chart);
    } catch (error) {
        console.error("Error creating chart:", error);
    }
});
