var lamssDC = lamssDC || {};

(function( eeof, $, undefined ) {
// ==============================
// 1 -- Define empty data sources
//      These should match the structure of the Python dictionaries
//      produced by the lamssDC_server module for this plot.
//      DEFAULT:
//      py: sources = {'target_plot1' : {'data' : {<key>:<val>} },
//                     'target_plot2' : {'data' : {<key>:<val>} } }
//      js: sources = {'target_plot1' : new Bokeh.ColumnDataSource({'data' : {<key>:<val>} }),
//                     'target_plot2' : new Bokeh.ColumnDataSource({'data' : {<key>:<val>} }) }

var sources = {
    ssp_measured: new Bokeh.ColumnDataSource({
        data: { c: [0,1], depth: [0,1], } }),
    ssp_binned: new Bokeh.ColumnDataSource({
        data: { c: [1,1], depth: [0,1], lsq_fit: [.5,1]} }),

    ssp_base: new Bokeh.ColumnDataSource({
        data: { c: [0,1], depth: [0,1], } }),

    ssp_render_base: new Bokeh.ColumnDataSource({
        data: { c: [0,1], depth: [0,1], } }),
    ssp_render_lsq: new Bokeh.ColumnDataSource({
        data: { c: [0.5,1], depth: [0,1], } }),
}


// ==========================================
// 2 -- Define desired tooltips for HoverTool

var my_tooltips = {
    line: new Bokeh.HoverTool({tooltips:[
        ['c',   '@c{0.00} m/s'],
        ['depth', '@depth{0.00 a}m'],
        ]}),
}


// =================================================
// 3 -- Make plots (figure objects) with hover tools
var p_ctd = Bokeh.Plotting.figure({frame_width: 150,height: 350,sizing_mode:'fixed',});
var p_eof = Bokeh.Plotting.figure({frame_width: 150,height: 350,sizing_mode:'fixed',});

p_ctd.add_tools(my_tooltips.line);
p_eof.add_tools(my_tooltips.line);


// ===============================
// 4 -- Add data/glyphs to figures

var p_render = [];

// add measurement,trend plots to CTD (left)
p_ctd.scatter({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_measured,legend_label:'Measurement',
    color:'gray',alpha:0.2});
p_ctd.line({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_binned,legend_label:'Trend',line_width:2});

// add baseline plots to EOF (right) (use ssp_render with opts.max_depth)
p_eof.line({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_base,legend_label:'Baseline',
    color:'black',alpha:0.2});
p_render.push(p_eof.line({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_render_base,legend_label:'Baseline',
    color:'black',alpha:0.2}));

// add trend,fit plots to EOF (right)
p_eof.line({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_binned,legend_label:'Trend',line_width:2});
p_eof.line({x:{field:'lsq_fit'},y:{field:'depth'},
    source:sources.ssp_binned,legend_label:'LSq fit',color:'red'});
p_render.push(p_eof.line({x:{field:'c'},y:{field:'depth'},
    source:sources.ssp_render_lsq,legend_label:'LSq fit',color:'red'}));

// ====================
// 5 -- Plot formatting

// set btr axis ranges
p_ctd.y_range = p_eof.y_range;
p_ctd.x_range = p_eof.x_range;

var plots = [p_ctd,p_eof];
for(var it in plots){
    plots[it].xaxes[0].axis_label = 'c [m/s]'
    plots[it].yaxes[0].axis_label = 'Depth [m]'
    plots[it].xaxes[0].ticker.desired_num_ticks = 3;
    plots[it].xaxes[0].major_label_orientation  = 45;
    plots[it].y_range.flipped = true;
}

// set renderers
p_eof.x_range.renderers = p_render;
p_eof.y_range.renderers = p_render;

// Do this to enable fallback to frame_width:
p_ctd.width = null;
p_eof.width = null;

p_ctd.legend.click_policy = 'hide';
p_eof.legend.click_policy = 'hide';

// We want frame_width instead of plot_width to make sure both plots
// have same canvas size, and to avoid sizing error; Bokeh complains
// if the allowable space (plot_width) is not enough to, say, fit the
// legend on the side, as we do here:
p_ctd.add_layout(p_ctd.legend,'left')
p_eof.add_layout(p_eof.legend,'right')

// ==============
// 6 -- Show plot
// show the plot, appending it to the end of the current section
Bokeh.Plotting.show(
    Bokeh.Plotting.gridplot([[p_ctd,p_eof]],{sizing_mode:'stretch_width',toolbar_location:'right'}),
    document.currentScript.parentElement);


// =====================================
// 7 -- Define sources and opts handlers

var opts = {max_depth:300}

function update_ssp_render(){
    var mask = sources.ssp_base.data.depth.map((a) => a <= opts.max_depth);
    sources.ssp_render_base.data.depth = sources.ssp_base.data.depth.filter((a,b) => mask[b]);
    sources.ssp_render_base.data.c = sources.ssp_base.data.c.filter((a,b) => mask[b]);

    var mask = sources.ssp_binned.data.depth.map((a) => a <= opts.max_depth);
    sources.ssp_render_lsq.data.depth = sources.ssp_binned.data.depth.filter((a,b) => mask[b]);
    sources.ssp_render_lsq.data.c = sources.ssp_binned.data.lsq_fit.filter((a,b) => mask[b]);

    sources.ssp_render_base.change.emit();
    sources.ssp_render_lsq.change.emit();
}

eeof.handle_sources = function(sources_in) {
    for (var src in sources){
        if( sources_in.hasOwnProperty(src) ){
            sources[src].data = sources_in[src];
            sources[src].change.emit();
        }
    }
    update_ssp_render();
}

eeof.handle_opts = function(opts_in) {
    if( opts_in.hasOwnProperty('max_depth')){
        opts.max_depth = opts_in.max_depth;
        update_ssp_render();
    }
}

eeof.target_id = 'plot_auv_eeof1';

eeof.sources = sources;

}( lamssDC.eeof = lamssDC.eeof || {}, jQuery ));

