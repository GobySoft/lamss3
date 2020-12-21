document.addEventListener('DOMContentLoaded', function(event){

clearTimeout(connect_timeout);
clearTimeout(connect_timeout);

// console.log($('#plot_btr1').html());

var plot_js = document.createElement('script');
document.getElementById('plot_btr1').appendChild(plot_js);
plot_js.type = 'text/javascript';
plot_js.src = 'plots/btr_plot.js';
// plot_js.src = 'plots/minimal.js';
// plot_js.onload = announce('loaded');

var plot_js = document.createElement('script');
document.getElementById('plot_auv_eeof1').appendChild(plot_js);
plot_js.type = 'text/javascript';
plot_js.src = 'plots/eeof.js';

var plot_js = document.createElement('script');
document.getElementById('plot_uvis1').appendChild(plot_js);
plot_js.type = 'text/javascript';
plot_js.src = 'plots/small_uvis.js';

var plot_js = document.createElement('script');
document.getElementById('plot_mdls_tda1').appendChild(plot_js);
plot_js.type = 'text/javascript';
plot_js.src = 'plots/tda_plot.js';

var plot_js = document.createElement('script');
document.getElementById('plot_tloss1').appendChild(plot_js);
plot_js.type = 'text/javascript';
plot_js.src = 'plots/tloss_display.js';

// document.getElementById('plot_btr1').innerHTML = '<script type="text/javascript" src="plots/btr_plot.js" onload=announce("loaded")></script>';

console.log('Added btr_plot.js');
// console.log($('#plot_btr1').html());

});