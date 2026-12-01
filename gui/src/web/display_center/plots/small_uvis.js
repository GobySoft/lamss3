var lamssDC = lamssDC || {};

(function( small_uvis, $, undefined ) {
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
    buoy: new Bokeh.ColumnDataSource({
        data: { x: [0], y: [0], depth: [0], } }),

    node_hist: new Bokeh.ColumnDataSource({
        data: { x: [0,1], y: [0,1], depth: [0,1], } }),

    node_hist_1: new Bokeh.ColumnDataSource({
        data: { x: [1], y: [1], depth: [1], } }),

    cable: new Bokeh.ColumnDataSource({
        data: { x: [.5,1], y: [0,1], depth: [0,1], } }),

    array: new Bokeh.ColumnDataSource({
        data: { x: [1,1], y: [0,1], depth: [0,1], } }),

    op_box: new Bokeh.ColumnDataSource({
        data: { xs: [[[[-2,2,2,-2],[-1.5,1.5,1.5,-1.5]]]],
                ys: [[[[-2,-2,2,2],[-1.5,-1.5,1.5,1.5]]]], } }),

    tgt_box: new Bokeh.ColumnDataSource({
        data: { x: [-1.5,1.5,1.5,-1.5],
                y: [-1.5,-1.5,1.5,1.5], } }),

    btr_contacts: new Bokeh.ColumnDataSource({
        data: { frame: [0], vals:  [0], } })
}


// ==========================================
// 2 -- Define desired tooltips for HoverTool

var my_tooltips = {
    xyz: new Bokeh.HoverTool({tooltips:[
        ['name', '$name'],
        ['x',    '@x{0.00} km'],
        ['y',    '@y{0.00} km'],
        ['depth', '@depth{0.00 a}m'],
        ]}),
    ssp: new Bokeh.HoverTool({tooltips:[
        ['c',   '@c{0.00} m/s'],
        ['depth', '@depth{0.00 a}m'],
        ]}),
}


// =================================================
// 3 -- Make plots (figure objects) with hover tools
var p_nav_y  = Bokeh.Plotting.figure({plot_width: 150,plot_height: 350,sizing_mode:'fixed',});
var p_nav    = Bokeh.Plotting.figure({plot_width: 350,plot_height: 350,sizing_mode:'stretch_width',match_aspect:true});
var p_nav_sm = Bokeh.Plotting.figure({plot_width: 150,plot_height: 150,sizing_mode:'fixed',match_aspect:true});
var p_nav_x  = Bokeh.Plotting.figure({plot_width: 350,plot_height: 150,sizing_mode:'stretch_width',});

p_nav_y.add_tools(my_tooltips.xyz);
p_nav.add_tools(my_tooltips.xyz);
p_nav_sm.add_tools(my_tooltips.xyz);
p_nav_x.add_tools(my_tooltips.xyz);

// ===============================
// 4 -- Add data/glyphs to figures

// add bounding boxes:
var plots = [p_nav,p_nav_sm];
for(var it in plots){
    plots[it].multi_polygons({field:'xs'},{field:'ys'},
        {source:sources.op_box,fill_color:'red',fill_alpha:0.1,line_width:1,line_color:'red',name:'op_box'});
    plots[it].patch({field:'x'},{field:'y'},
        {source:sources.tgt_box,fill_color:null,line_width:4,line_color:'green',name:'tgt_box'});
}

// add BUOY
var p_render = [p_nav.circle({field:'x'},{field:'y'},
    {source:sources.buoy, color:'red',size:8,name:'buoy'})];
p_nav_sm.circle({field:'x'},{field:'y'},
    {source:sources.buoy, color:'red',size:8,name:'buoy'});

// add AUV nav history
p_render.push(p_nav.line({field:'x'},{field:'y'},
    {source:sources.node_hist,line_color:'mediumorchid',name:'history'}));
p_nav_sm.line({field:'x'},{field:'y'},
    {source:sources.node_hist,line_color:'mediumorchid',name:'history'});
p_nav_x.line({field:'x'},{field:'depth'},
    {source:sources.node_hist,line_color:'mediumorchid',name:'history'});
p_nav_y.line({field:'depth'},{field:'y'},
    {source:sources.node_hist,line_color:'mediumorchid',name:'history'});

// add AUV nav latest
p_nav.circle({field:'x'},{field:'y'},
    {source:sources.node_hist_1,line_color:'mediumorchid',name:'vehicle'});
p_nav_sm.circle({field:'x'},{field:'y'},
    {source:sources.node_hist_1,line_color:'mediumorchid',name:'vehicle'});
p_nav_x.circle({field:'x'},{field:'depth'},
    {source:sources.node_hist_1,line_color:'mediumorchid',name:'vehicle'});
p_nav_y.circle({field:'depth'},{field:'y'},
    {source:sources.node_hist_1,line_color:'mediumorchid',name:'vehicle'});

// add CABLE
p_render.push(p_nav.line({field:'x'},{field:'y'},
    {source:sources.cable,line_color:'blue',name:'cable'}));
p_nav_sm.line({field:'x'},{field:'y'},
    {source:sources.cable,line_color:'blue',name:'cable'});
p_nav_x.line({field:'x'},{field:'depth'},
    {source:sources.cable,line_color:'blue',name:'cable'});
p_nav_y.line({field:'depth'},{field:'y'},
    {source:sources.cable,line_color:'blue',name:'cable'});

// add ARRAY
p_render.push(p_nav.line({field:'x'},{field:'y'},
    {source:sources.array,line_color:'blue',line_width:2,name:'array'}));
p_nav_sm.line({field:'x'},{field:'y'},
    {source:sources.array,line_color:'blue',line_width:2,name:'array'});
p_nav_x.line({field:'x'},{field:'depth'},
    {source:sources.array,line_color:'blue',line_width:2,name:'array'});
p_nav_y.line({field:'depth'},{field:'y'},
    {source:sources.array,line_color:'blue',line_width:2,name:'array'});


// ====================
// 5 -- Plot formatting

// set renderers
p_nav.x_range.renderers = p_render;
p_nav.y_range.renderers = p_render;

p_nav_sm.border_fill_color = 'lightskyblue';
p_nav_sm.border_fill_alpha = 0.2;

// p_ctd.border_fill_color    = 'lightskyblue';
// p_ctd.border_fill_alpha    = 0.2;

p_nav_x.x_range = p_nav.x_range;
p_nav_y.y_range = p_nav.y_range;

// This depth-based linking would be nice,
// but causes the JS render to flicker:
// p_nav_x.y_range = p_nav_y.x_range;

p_nav.xaxis[0].major_label_text_font_size = '0pt';
p_nav.yaxis[0].major_label_text_font_size = '0pt';

p_nav_x.xaxis[0].axis_label = 'X [km]';
p_nav_y.yaxis[0].axis_label = 'Y [km]';

p_nav_x.yaxis[0].axis_label = 'Depth [m]';
p_nav_y.xaxis[0].axis_label = 'Depth [m]';

p_nav_x.y_range.flipped = true;
p_nav_y.x_range.flipped = true;

p_nav_sm.xaxis[0].axis_label = 'X [km]';
p_nav_sm.yaxis[0].axis_label = 'Y [km]';

// p_ctd.xaxis[0].axis_label = 'c [m/s]';
// p_ctd.yaxis[0].axis_label = 'Depth [m]';
// p_ctd.xaxis[0].ticker.desired_num_ticks = 2;
// p_ctd.xaxis[0].major_label_orientation  = 45;
// p_ctd.y_range.flipped = true;

// Pull the names from the glyphs to the renderers
for (var pp of [p_nav,p_nav_sm,p_nav_x,p_nav_y]){
    for (var rr of pp.renderers){
        if (rr.glyph.name != null && rr.name == null){
            rr.name = rr.glyph.name;
        }
    }
}

// Add Div with Title/Timestamp string
// Collect through [opts]
var tstr = "small uVis – vehicle track : ";
var timestamp = new Bokeh.Widgets.Div({text:tstr + "INIT",align:'center',sizing_mode:'stretch_width',style:{fontWeight:'bold'}});
// Necessary to enable adding in gridplot
timestamp.toolbar = {tools:[]};

// var timestamp = document.createElement("Div");
// timestamp.style = "width: 100%; text-align: center; display: block; font-weight: bold;";
// timestamp.id = "small_uvis_timestamp"
// timestamp.innerHTML = tstr + "INIT";

// var theParent = document.currentScript.parentElement.parentElement;
// theParent.parentElement.insertBefore(timestamp,theParent);


// ==============
// 6 -- Show plot
// show the plot, appending it to the end of the current section
Bokeh.Plotting.show(
    Bokeh.Plotting.gridplot([[null,timestamp],[p_nav_y,p_nav],[p_nav_sm,p_nav_x]],{sizing_mode:'stretch_width',toolbar_location:'right'}),
    document.currentScript.parentElement);


// =====================================
// 7 -- Define sources and opts handlers

function update_node_hist_1(){
    for( var it in sources.node_hist.data ){
        var idx = sources.node_hist.data[it].length-1;
        sources.node_hist_1.data[it] = [sources.node_hist.data[it][idx]];
    }
    sources.node_hist_1.change.emit();
}

small_uvis.handle_sources = function(sources_in) {
    for (var src in sources){
        if( sources_in.hasOwnProperty(src) ){
            sources[src].data = sources_in[src];
            sources[src].change.emit();
        }
    }
    update_node_hist_1();
}

small_uvis.handle_opts = function(opts_in) {
    // handle opts
    if( opts_in.hasOwnProperty('timestamp') ){
        // timestamp.innerHTML = tstr + opts_in.timestamp;
        timestamp.text = tstr + opts_in.timestamp;
    }
}

small_uvis.target_id = 'plot_uvis1';

small_uvis.sources = sources;

}( lamssDC.small_uvis = lamssDC.small_uvis || {}, jQuery ));

