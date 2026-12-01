var lamssDC = lamssDC || {};

(function( btr_plot2, $, undefined ) {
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
    btr_lines: new Bokeh.ColumnDataSource({
        data: { btr_trend: [0,1], btr_latest: [1,0], ynet: [0,1], } }),

    btr_image: new Bokeh.ColumnDataSource({
        data: { image:lamssDC_images([[[0,1],[1,0]]]), x: [0], y: [0], dw: [1], dh: [1], } }),

    btr_contacts: new Bokeh.ColumnDataSource({
        data: { frame: [0], vals:  [0], } })
}


// ==========================================
// 2 -- Define desired tooltips for HoverTool

var my_tooltips = {
    line: new Bokeh.HoverTool({tooltips:[
        ['trend',   '@btr_trend{0.00} dB'],
        ['latest',   '@btr_latest{0.00} dB'],
        ['bearing', '@ynet{0.00} deg'],
        ]}),
    image: new Bokeh.HoverTool({tooltips:[
        ['index',   '$x{0}'],
        ['bearing', '$y{0.00} deg'],
        ['noise',   '@{image} dB'],
        ]}),
}

// In its current form (v2.2.3), default formatters for @var,
//   related to named field "var" in ColumnDataSource
//   are not automatically set in JS flavor; $x/$y are given
//   for cursor position in data space, and are included

// my_tooltips.line.formatters = {'@x':'numeral','@y':'numeral'}
// my_tooltips.line.formatters = {'@x':'numeral','@ynet':'numeral'}
// my_tooltips.image.formatters = {'$x':'printf','$y':'printf'}


// =================================================
// 3 -- Make plots (figure objects) with hover tools
var p_btr_lines = Bokeh.Plotting.figure({width: 175,height: 350,sizing_mode:'fixed',});
var p_btr_image = Bokeh.Plotting.figure({width: 750,height: 350,sizing_mode:'stretch_width',});

p_btr_lines.add_tools(my_tooltips.line);
p_btr_image.add_tools(my_tooltips.image);


// ===============================
// 4 -- Add data/glyphs to figures

// add btr line plots
p_btr_lines.line({field:'btr_trend'},{field:'ynet'},
    {source:sources.btr_lines,legend_label:'Trend'});
p_btr_lines.line({field:'btr_latest'},{field:'ynet'},
    {source:sources.btr_lines,color:'red',legend_label:'Latest'});

// add btr waterfall plot
var cmap = new Bokeh.LinearColorMapper({
    palette:Bokeh.Palettes.Viridis256,low:0,high:10,nan_color:'white'});
var cbar = new Bokeh.ColorBar({
    color_mapper:cmap,label_standoff:12,border_line_color:null,location:[0,0]});
p_btr_image.add_layout(cbar,'right');

p_btr_image.image({
    image:{field:'image'},
    x:{field:'x'},
    y:{field:'y'},
    dw:{field:'dw'},
    dh:{field:'dh'},
    color_mapper: cmap,
    source:sources.btr_image,
});

// add contacts to waterfall image
var btr_contacts = p_btr_image.scatter({field:'frame'},{field:'vals'},
    {source:sources.btr_contacts,color:'white'});


// ====================
// 5 -- Plot formatting

// set btr axis ranges
p_btr_lines.y_range = p_btr_image.y_range;

// remove excess whitespace around image
p_btr_image.x_range.range_padding = 0;
p_btr_image.y_range.range_padding = 0;

// make range_padding change persistent across "resets"
p_btr_image.x_range._initial_range_padding = 0;
p_btr_image.y_range._initial_range_padding = 0;

// set plot labels
p_btr_lines.xaxes[0].axis_label = 'Noise [dB]';
p_btr_lines.xaxes[0].ticker.desired_num_ticks = 3;
p_btr_lines.yaxes[0].axis_label = 'Bearing [deg]';

p_btr_image.xaxes[0].axis_label = 'Frame [index]';
p_btr_image.yaxes[0].major_label_text_font_size = '0pt';
p_btr_image.title.text = 'Beam Power [dB]';
p_btr_image.title_location = 'right';
p_btr_image.title.align = 'center';

// Add Div with Title/Timestamp string
// Collect through [opts]
var tstr = "Bearing Time Record : ";
var timestamp = new Bokeh.Widgets.Div({text:tstr + "INIT",align:'center',sizing_mode:'stretch_width',styles:{'font-weight':'bold'}});
// Necessary to enable adding in gridplot
timestamp.toolbar = {tools:[]};

// var timestamp = document.createElement("Div");
// timestamp.style = "width: 100%; text-align: center; display: block; font-weight: bold;";
// timestamp.id = "btr_timestamp"
// timestamp.innerHTML = tstr + "INIT";
// var theParent = document.currentScript.parentElement.parentElement;
// theParent.parentElement.insertBefore(timestamp,theParent);


// ==============
// 6 -- Show plot
// show the plot, appending it to the end of the current section
Bokeh.Plotting.show(
    Bokeh.Plotting.gridplot([[null,timestamp],[p_btr_lines,p_btr_image]],{sizing_mode:'stretch_width',toolbar_location:'right'}),
    document.currentScript.parentElement);

// async function show(){

//     var plot_view = await Bokeh.Plotting.show(
//         Bokeh.Plotting.gridplot([[p_btr_lines,p_btr_image]],{sizing_mode:'stretch_width'}),
//         document.currentScript.parentElement);

//     // set manual ranges with async+await;
//     // they seem not to take unless called after plot is rendered
//     p_btr_image.x_range.start = sources.btr_image.data.x[0];
//     p_btr_image.x_range.end   = sources.btr_image.data.x[0] + sources.btr_image.data.dw[0];

//     p_btr_image.y_range.start = sources.btr_image.data.y[0];
//     p_btr_image.y_range.end   = sources.btr_image.data.y[0] + sources.btr_image.data.dh[0];
// }

// show();


// =====================================
// 7 -- Define sources and opts handlers

btr_plot2.handle_sources = function(sources_in) {
    for (var src in sources){
        if( sources_in.hasOwnProperty(src) ){
            sources[src].data = sources_in[src];
            sources[src].change.emit();
        }
    }
}

btr_plot2.handle_opts = function(opts_in) {
    if( opts_in.hasOwnProperty('bstat')){
        if( opts_in.bstat == 1 ){
            btr_contacts.glyph.fill_color = 'white';
            btr_contacts.glyph.line_color = 'white';
        }
        if( opts_in.bstat == 2 ){
            btr_contacts.glyph.fill_color = 'red';
            btr_contacts.glyph.line_color = 'red';
        }
    }

    if( opts_in.hasOwnProperty('cmap') ){
        if( opts_in.cmap.hasOwnProperty('low') ){cmap.low = opts_in.cmap.low;}
        if( opts_in.cmap.hasOwnProperty('high') ){cmap.high = opts_in.cmap.high;}
    }

    if( opts_in.hasOwnProperty('timestamp') ){
        // timestamp.innerHTML = tstr + opts_in.timestamp;
        timestamp.text = tstr + opts_in.timestamp;
    }
}

btr_plot2.target_id = 'plot_uvis2';

btr_plot2.sources = sources;

}( lamssDC.btr_plot2 = lamssDC.btr_plot2 || {}, jQuery ));


