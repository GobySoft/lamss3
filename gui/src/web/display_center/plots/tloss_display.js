var lamssDC = lamssDC || {};

(function( tloss_display, $, undefined ) {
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
    tl_ssp: new Bokeh.ColumnDataSource({
        data: { c: [0,1], depth: [0,1], } }),

    tl_image: new Bokeh.ColumnDataSource({
        data: { image:lamssDC_images([[[0,1],[1,0]]]), x: [0], y: [1], dw: [1], dh: [1], } }),

    tl_render: new Bokeh.ColumnDataSource({
        data: { c: [0,1], depth: [0,1], } }),

    veh2_hist: new Bokeh.ColumnDataSource({
        data: { r: [0,1], depth: [0,1], } }),

    labels: new Bokeh.ColumnDataSource({
        data: { r: [1,1], depth: [0,1], names: ['veh1','veh2'], } }),
}


// ==========================================
// 2 -- Define desired tooltips for HoverTool

var my_tooltips = {
    line: new Bokeh.HoverTool({tooltips:[
        ['c',     '@c{0.00} m/s'],
        ['depth', '@depth{0.00 a}m'],
        ]}),
    image: new Bokeh.HoverTool({tooltips:[
        ['range', '$x{0.00 a}m'],
        ['depth', '$y{0.00 a}m'],
        ['TL',    '@{image} dB'],
        ]}),
}


// =================================================
// 3 -- Make plots (figure objects) with hover tools
var p_ssp = Bokeh.Plotting.figure({width: 175,height: 350,sizing_mode:'fixed',});
var p_shd = Bokeh.Plotting.figure({width: 750,height: 350,sizing_mode:'stretch_width',});

p_ssp.add_tools(my_tooltips.line);
p_shd.add_tools(my_tooltips.image);


// ===============================
// 4 -- Add data/glyphs to figures

var p_render = []

// add ssp line plots
p_ssp.line(  {field:'c'},{field:'depth'},{source:sources.tl_ssp});
p_ssp.scatter({field:'c'},{field:'depth'},{source:sources.tl_ssp});
p_render.push(p_ssp.scatter({field:'c'},{field:'depth'},{source:sources.tl_render,size:0}));

// add TL waterfall plot
var cmap = new Bokeh.LinearColorMapper({
    palette:Bokeh.Palettes.Viridis256,low:0,high:10,nan_color:'white'});
var cbar = new Bokeh.ColorBar({
    color_mapper:cmap,label_standoff:12,border_line_color:null,location:[0,0]});
p_shd.add_layout(cbar,'right');

p_shd.image({
    image:{field:'image'},
    x:{field:'x'},
    y:{field:'y'},
    dw:{field:'dw'},
    dh:{field:'dh'},
    color_mapper: cmap,
    source:sources.tl_image,
});

// add vehicle history to r,z image
p_shd.scatter({field:'r'},{field:'depth'},
    {source:sources.veh2_hist,color:'red'});

// add latest positions and labels
p_shd.scatter({field:'r'},{field:'depth'},
    {source:sources.labels,color:'red',size:8});
labels = new Bokeh.LabelSet({x:{field:'r'},y:{field:'depth'},text:{field:'names'},source:sources.labels,text_color:'red'});
p_shd.add_layout(labels);


// ====================
// 5 -- Plot formatting

// set ssp y-axis range to match SHD
p_ssp.y_range = p_shd.y_range;
p_ssp.y_range.flipped = true;

// remove excess whitespace around image
p_shd.x_range.range_padding = 0;
p_shd.y_range.range_padding = 0;

// make range_padding change persistent across "resets"
p_shd.x_range._initial_range_padding = 0;
p_shd.y_range._initial_range_padding = 0;

// set plot labels
p_ssp.xaxes[0].axis_label = 'Sound Speed [m/s]';
p_ssp.xaxes[0].ticker.desired_num_ticks = 3;
p_ssp.yaxes[0].axis_label = 'Depth [m]';

p_shd.xaxes[0].axis_label = 'Range [km]';
p_shd.yaxes[0].major_label_text_font_size = '0pt';
p_shd.title.text = 'Transmission Loss [dB]';
p_shd.title_location = 'right';
p_shd.title.align = 'center';

// set renderers
p_ssp.x_range.renderers = p_render;
p_ssp.y_range.renderers = p_render;

// Add Div with Title/Timestamp string
// Collect through [opts]
var tstr = "ENV : ";
var timestamp = new Bokeh.Widgets.Div({text:tstr + "INIT",align:'center',sizing_mode:'stretch_width',styles:{'font-weight':'bold'}});
// Necessary to enable adding in gridplot
timestamp.toolbar = {tools:[]};


// ==============
// 6 -- Show plot
// show the plot, appending it to the end of the current section
Bokeh.Plotting.show(
    Bokeh.Plotting.gridplot([[null,timestamp],[p_ssp,p_shd]],{sizing_mode:'stretch_width',toolbar_location:'right'}),
    document.currentScript.parentElement);


// =====================================
// 7 -- Define sources and opts handlers

tloss_display.handle_sources = function(sources_in) {
    for (var src in sources){
        if( sources_in.hasOwnProperty(src) ){
            sources[src].data = sources_in[src];
            sources[src].change.emit();
        }
    }
}

tloss_display.handle_opts = function(opts_in) {
    if( opts_in.hasOwnProperty('cmap') ){
        if( opts_in.cmap.hasOwnProperty('low') ){cmap.low = opts_in.cmap.low;}
        if( opts_in.cmap.hasOwnProperty('high') ){cmap.high = opts_in.cmap.high;}
    }

    if( opts_in.hasOwnProperty('timestamp') ){
        // timestamp.innerHTML = tstr + opts_in.timestamp;
        timestamp.text = tstr + opts_in.timestamp;
    }
}

tloss_display.target_id = 'plot_tloss1';

tloss_display.sources = sources;

}( lamssDC.tloss_display = lamssDC.tloss_display || {}, jQuery ));


