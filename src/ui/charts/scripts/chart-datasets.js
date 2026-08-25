// chart-datasets.js - Централизованное управление датасетами графика

function getInspectionDatasetConfig() {
    return {
        label: 'Инспекция',
        yAxisID: 'y',
        borderColor: 'rgb(255, 0, 0)',
        backgroundColor: 'rgb(255, 0, 0)',
        pointRadius: 3,
        pointStyle: 'triangle',
        showLine: true,
        order: 2,
        fill: false
    };
}

function getTemperatureDatasetConfig() {
    return {
        label: 'Температура (°C)',
        yAxisID: 'y',
        borderColor: 'rgb(75, 192, 192)',
        backgroundColor: 'rgba(75, 192, 192, 0.2)',
        tension: 0.1,
        fill: true,
        pointRadius: 2,
        order: 1
    };
}

function getUpperBoundDatasetConfig() {
    return {
        label: 'Верхняя граница',
        borderColor: 'rgba(255, 99, 132, 0.8)',
        borderWidth: 2,
        borderDash: [6, 4],
        backgroundColor: 'transparent',
        pointRadius: 0,
        fill: false,
        order: 0,
        yAxisID: 'y'
    };
}

function getLowerBoundDatasetConfig() {
    return {
        label: 'Нижняя граница',
        borderColor: 'rgba(255, 159, 64, 0.8)',
        borderWidth: 2,
        borderDash: [6, 4],
        backgroundColor: 'transparent',
        pointRadius: 0,
        fill: false,
        order: 0,
        yAxisID: 'y'
    };
}

function getHumidityUpperBoundDatasetConfig() {
    return {
        label: 'Верхняя граница влажности',
        borderColor: 'rgba(0, 188, 212, 0.8)',
        borderWidth: 2,
        borderDash: [6, 4],
        backgroundColor: 'transparent',
        pointRadius: 0,
        fill: false,
        order: 0,
        yAxisID: 'yRight'
    };
}

function getHumidityLowerBoundDatasetConfig() {
    return {
        label: 'Нижняя граница влажности',
        borderColor: 'rgba(63, 81, 181, 0.8)',
        borderWidth: 2,
        borderDash: [6, 4],
        backgroundColor: 'transparent',
        pointRadius: 0,
        fill: false,
        order: 0,
        yAxisID: 'yRight'
    };
}

function getHumidityDatasetConfig() {
    return {
        label: 'Влажность (%)',
        yAxisID: 'yRight',
        borderColor: 'rgb(54, 162, 235)',
        backgroundColor: 'rgba(54, 162, 235, 0.2)',
        tension: 0.1,
        fill: true,
        pointRadius: 2,
        order: 2
    };
}

// External-sensor variants — same axes as their internal counterparts (temperature
// stays on 'y', humidity stays on 'yRight'), never a separate scale, so toggling them
// on/off never mixes temperature and humidity ranges together.
function getTemperatureOutDatasetConfig() {
    return {
        label: 'Температура внешняя (°C)',
        yAxisID: 'y',
        borderColor: 'rgb(155, 89, 182)',
        backgroundColor: 'rgba(155, 89, 182, 0.2)',
        tension: 0.1,
        fill: true,
        pointRadius: 2,
        order: 1
    };
}

function getHumidityOutDatasetConfig() {
    return {
        label: 'Влажность внешняя (%)',
        yAxisID: 'yRight',
        borderColor: 'rgb(230, 126, 34)',
        backgroundColor: 'rgba(230, 126, 34, 0.2)',
        tension: 0.1,
        fill: true,
        pointRadius: 2,
        order: 2
    };
}

// Ключевые метки датасетов для поиска
const DATASET_KEYS = {
    TEMPERATURE: 'Температура (°C)',
    UPPER_BOUND: 'Верхняя граница',
    LOWER_BOUND: 'Нижняя граница',
    HUMIDITY_UPPER_BOUND: 'Верхняя граница влажности',
    HUMIDITY_LOWER_BOUND: 'Нижняя граница влажности',
    INSPECTION: 'Инспекция',
    HUMIDITY: 'Влажность (%)',
    TEMPERATURE_OUT: 'Температура внешняя (°C)',
    HUMIDITY_OUT: 'Влажность внешняя (%)'
};