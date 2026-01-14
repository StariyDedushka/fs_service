import Chart from 'chart.js/auto'

new Chart(
	document.getElementById('temp_humidity'),
	{
		type: 'bar'
		data: {
			labels: data.map(row  = > row.year),
